// 音の部分の自動テスト + 試聴用の音を書き出すプログラム(DAW は不要)
//   g++ -std=c++17 -O2 tests/render.cpp -o render
//   ./render [出力フォルダー]     フォルダーを書くと、聴き比べ用の wav も書き出す
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../Source/dsp/Engine.h"
#include "../Source/Presets.h"

using namespace hdm;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    if (! ok) { ++failures; std::printf ("NG: %s\n", what.c_str()); }
}

// ───────────── 部品 ─────────────
struct Ev { int track; float velocity; long sample; };

struct Run
{
    std::vector<Ev> events;
    std::vector<float> audio;   // 左右交互(必要なときだけ)
    float peak = 0.0f;
    double sumSquares = 0.0;
    long count = 0;
    bool finite = true;
};

// seconds 秒ぶん、block サンプルずつ動かす。host = true なら DAW の再生に合わせる(startBeat から)
static Run runEngine (Engine& e, double seconds, int block, double sr, bool host, double bpm, double startBeat, bool keepAudio = false)
{
    Run run;
    std::vector<float> l (static_cast<size_t> (block)), r (static_cast<size_t> (block));
    const long total = static_cast<long> (seconds * sr);
    long done = 0;
    while (done < total)
    {
        const int n = static_cast<int> (std::min<long> (total - done, block));
        const double beat = startBeat + static_cast<double> (done) / sr * bpm / 60.0;
        e.setTransport (host ? bpm : 0.0, host, host ? beat : 0.0);
        e.beginBlock();
        e.render (l.data(), r.data(), n);
        for (int i = 0; i < e.getSeqEventCount(); ++i)
            run.events.push_back ({ e.getSeqEvent (i).track, e.getSeqEvent (i).velocity, done + e.getSeqEvent (i).sample });
        for (int i = 0; i < n; ++i)
            for (float v : { l[static_cast<size_t> (i)], r[static_cast<size_t> (i)] })
            {
                if (! std::isfinite (v)) run.finite = false;
                run.peak = std::max (run.peak, std::fabs (v));
                run.sumSquares += static_cast<double> (v) * v;
                ++run.count;
                if (keepAudio) run.audio.push_back (v);
            }
        done += n;
    }
    return run;
}

// 効果を全部切った、タイミング確認用の設定
static Params cleanParams()
{
    Params p;
    p.wobble = 0; p.rot = 0; p.cheap = 0; p.hiss = 0; p.muffle = 18000.0f;
    p.dlyMix = 0; p.revMix = 0; p.warm = 0; p.volume = 0.7f;
    p.loose = 0; p.swing = 0; p.feel = 1; p.depth = 1.0f; p.tempo = 100.0f;
    return p;
}

static void setupEngine (Engine& e, const Params& p, int rhythm, int variation, double sr)
{
    const auto& r = getRhythm (rhythm);
    e.prepare (sr);
    e.setParams (p);
    e.setPattern (toPattern (r, variation), r.perBeat, r.length);
    e.snapToParams();
}

static std::vector<Ev> eventsOf (const Run& run, int track)
{
    std::vector<Ev> out;
    for (const auto& e : run.events) if (e.track == track) out.push_back (e);
    return out;
}

static void writeWav (const std::string& path, const std::vector<float>& data, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { check (false, "cannot write " + path); return; }
    auto u32 = [f] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const std::uint32_t bytes = static_cast<std::uint32_t> (data.size() * 2);
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (static_cast<std::uint32_t> (sr)); u32 (static_cast<std::uint32_t> (sr) * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (float v : data) u16 (static_cast<std::uint16_t> (static_cast<std::int16_t> (clampf (v, -1, 1) * 32767.0f)));
    std::fclose (f);
}

// ───────────── テスト ─────────────
static void testPresetData()
{
    for (int i = 0; i < kNumRhythms; ++i)
    {
        const auto& r = getRhythm (i);
        check (r.perBeat >= 2 && r.perBeat <= 4, std::string ("perBeat: ") + r.name);
        check (r.length >= 1 && r.length <= kNumSteps, std::string ("length: ") + r.name);
        const int beats = r.length / r.perBeat;
        check (r.length % r.perBeat == 0 && beats >= 3 && beats <= 4, std::string ("whole beats: ") + r.name);
        check (r.tempo >= 40.0f && r.tempo <= 240.0f, std::string ("tempo: ") + r.name);
        for (int variation = 0; variation < 2; ++variation)
        {
            const char* const* rows = variation ? r.b : r.a;
            int hits = 0;
            for (int t = 0; t < kNumTracks; ++t)
            {
                check (countSteps (rows[t]) == r.length, std::string ("row length: ") + r.name + (variation ? " B / " : " A / ") + kTrackNames[t]);
                for (const char* c = rows[t]; *c; ++c)
                    check (*c == '.' || *c == 'o' || *c == 'x' || *c == 'X' || *c == ' ', std::string ("row char: ") + r.name);
            }
            const auto pattern = toPattern (r, variation);
            for (const auto& row : pattern) for (auto v : row) if (v > 0) ++hits;
            check (hits >= 4, std::string ("rhythm has hits: ") + r.name);
        }
        // B は A より音が多い(バリエーションとして意味がある)
        int a = 0, b = 0;
        for (const auto& row : toPattern (r, 0)) for (auto v : row) if (v > 0) ++a;
        for (const auto& row : toPattern (r, 1)) for (auto v : row) if (v > 0) ++b;
        check (b >= a, std::string ("B is at least as busy as A: ") + r.name);
    }
    for (int i = 0; i < kNumKits; ++i)
    {
        const auto& k = getKit (i);
        const Params p = getKitParams (i);
        check (k.category >= 0 && k.category < kNumKitCategories, std::string ("kit category: ") + k.name);
        check (p.hiss <= 0.15f, std::string ("kit hiss stays modest: ") + k.name);
        check (p.muffle >= 500.0f && p.muffle <= 18000.0f, std::string ("kit muffle: ") + k.name);
        check (p.kickLevel > 0.3f && p.snareLevel > 0.3f && p.hatLevel > 0.2f, std::string ("kit levels: ") + k.name);
        check (p.swing == Params().swing && p.tempo == Params().tempo && p.feel == Params().feel, std::string ("kit leaves performance params alone: ") + k.name);
    }
    int resolved = 0;
    for (int i = 0; i < kNumParams; ++i)
    {
        check (kParams[i].min < kParams[i].max, std::string ("param range: ") + kParams[i].id);
        check (kParams[i].def >= kParams[i].min && kParams[i].def <= kParams[i].max, std::string ("param default: ") + kParams[i].id);
        check (paramIndexOf (kParams[i].id) == i, std::string ("param id unique: ") + kParams[i].id);
        ++resolved;
    }
    for (int f = 0; f < kNumFeels; ++f)
        for (int t = 0; t < kNumTracks; ++t)
            check (kFeelOffsets[f][t] >= -kMaxEarlyBeats, std::string ("feel offset within look-ahead: ") + kFeelNames[f]);
    // レイドバックは、スネアがキックより遅れる
    check (kFeelOffsets[3][kSnare] > kFeelOffsets[3][kKick] + 0.04f, "laid back: snare lags the kick");
    std::printf ("preset data: %d rhythms (A/B), %d kits, %d params checked\n", kNumRhythms, kNumKits, resolved);
}

// 1つずつの音: 聞こえる大きさ・有限・ちゃんと消える・頭にクリックがない・長さ
static void testOneShots()
{
    std::printf ("\none-shot (default kit, rms-envelope -40 dB time)\n");
    std::printf ("  %-8s peak   t-40dB  first-sample\n", "voice");
    const double sr = 48000.0;
    for (int t = 0; t < kNumTracks; ++t)
    {
        Engine e;
        Params p = cleanParams();
        p.warm = 0.0f; p.volume = 0.7f;
        e.prepare (sr);
        e.setParams (p);
        e.snapToParams();
        e.trigger (t, 1.0f);
        std::vector<float> l (96000), r (96000);
        e.render (l.data(), r.data(), 96000);

        float peak = 0.0f;
        for (float v : l) peak = std::max (peak, std::fabs (v));
        // 5 ミリ秒ごとの rms の包みが、最大より 40 dB 下がるまでの時間
        const int win = static_cast<int> (0.005 * sr);
        std::vector<float> env;
        for (size_t i = 0; i + static_cast<size_t> (win) <= l.size(); i += static_cast<size_t> (win))
        {
            double s = 0; for (int k = 0; k < win; ++k) s += static_cast<double> (l[i + static_cast<size_t> (k)]) * l[i + static_cast<size_t> (k)];
            env.push_back (static_cast<float> (std::sqrt (s / win)));
        }
        float top = 0; for (float v : env) top = std::max (top, v);
        double t40 = 0; for (size_t i = 0; i < env.size(); ++i) if (env[i] > top * 0.01f) t40 = (static_cast<double> (i) + 1.0) * 0.005;
        std::printf ("  %-8s %.3f  %.3f   %.4f\n", kTrackNames[t], peak, t40, std::fabs (l[0]));

        check (peak > 0.04f, std::string ("audible: ") + kTrackNames[t]);
        check (peak < 0.95f, std::string ("not too hot: ") + kTrackNames[t]);
        check (std::fabs (l[0]) < 0.02f, std::string ("no click at the start: ") + kTrackNames[t]);
        static const double maxT40[kNumTracks] = { 0.55, 0.45, 0.12, 1.2, 0.12, 0.30, 0.50, 0.60 };
        check (t40 <= maxT40[t], std::string ("short and round: ") + kTrackNames[t]);
        check (t40 >= 0.01, std::string ("not a blip: ") + kTrackNames[t]);
    }
}

static void testAllKitsAndRhythms()
{
    std::printf ("\nall rhythms x kits x feels (finite, peak, level)\n");
    float worstPeak = 0.0f;
    double minRms = 1.0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int rhythm = 0; rhythm < kNumRhythms; ++rhythm)
            for (int variation = 0; variation < 2; ++variation)
            {
                if (sr != 48000.0 && rhythm % 5 != 0) continue;
                const int kit = (rhythm * 3 + variation) % kNumKits;
                Params p = getKitParams (kit);
                p.feel = static_cast<float> ((rhythm + variation * 2) % kNumFeels);
                p.depth = 1.0f;
                p.loose = 0.5f;
                p.swing = rhythm % 3 == 0 ? 0.4f : 0.0f;
                p.tempo = getRhythm (rhythm).tempo;
                p.play = 1.0f;

                Engine e;
                setupEngine (e, p, rhythm, variation, sr);
                const double bar = 60.0 / p.tempo * getRhythm (rhythm).length / getRhythm (rhythm).perBeat;
                const auto run = runEngine (e, bar * 4.0, 256, sr, false, 0, 0);
                const double rms = std::sqrt (run.sumSquares / static_cast<double> (run.count));
                worstPeak = std::max (worstPeak, run.peak);
                minRms = std::min (minRms, rms);
                const std::string who = std::string (getRhythm (rhythm).name) + (variation ? " B" : " A") + " / " + getKit (kit).name;
                check (run.finite, "finite: " + who);
                check (run.peak <= 1.0f, "peak <= 1: " + who);
                check (rms > 0.01, "not silent: " + who);
                check (! run.events.empty(), "has events: " + who);
            }
    std::printf ("  worst peak %.3f, quietest rms %.3f\n", worstPeak, minRms);
    check (worstPeak < 0.98f, "no rhythm touches the ceiling");
}

// 全部同時に鳴らしても、音割れせず、ちゃんと消える
static void testSimultaneousAndTail()
{
    for (int k = 0; k < kNumKits; ++k)
    {
        Engine e;
        Params p = getKitParams (k);
        p.hiss = 0.1f;
        e.prepare (48000.0);
        e.setParams (p);
        e.snapToParams();
        for (int t = 0; t < kNumTracks; ++t) e.trigger (t, 1.0f);
        auto all = runEngine (e, 0.5, 256, 48000.0, false, 0, 0);
        check (all.finite && all.peak <= 1.0f, std::string ("all at once: ") + getKit (k).name);
        Run tail;
        for (int s = 0; s < 40; ++s)
        {
            tail = runEngine (e, 1.0, 512, 48000.0, false, 0, 0);
            if (tail.peak < 5.0e-4f) break;
        }
        check (tail.peak < 1.0e-3f, std::string ("tail dies away: ") + getKit (k).name);
    }
}

// 内蔵リズムの間隔(ジャスト・SWING なし)
static void testStepTiming()
{
    const double sr = 48000.0;
    Params p = cleanParams();
    p.feel = 1;
    p.tempo = 120.0f;
    p.play = 1.0f;
    Engine e;
    setupEngine (e, p, 0, 0, sr);   // 8 BEAT A: hat が 8 分音符
    const auto run = runEngine (e, 4.0, 256, sr, false, 0, 0);
    const auto hats = eventsOf (run, kHat);
    check (hats.size() >= 15, "8 beat: hat events");
    double worst = 0;
    for (size_t i = 1; i < hats.size(); ++i)
        worst = std::max (worst, std::fabs (static_cast<double> (hats[i].sample - hats[i - 1].sample) - 0.25 * sr));
    std::printf ("\nstep spacing (8 beat, 120 bpm, 8th hats): worst error %.1f samples\n", worst);
    check (worst <= 2.0, "8th-note spacing is even");

    // 3連(SHUFFLE): 1拍の 3 分の 1 ごと
    Engine s;
    setupEngine (s, p, 3, 0, sr);
    const auto sRun = runEngine (s, 4.0, 256, sr, false, 0, 0);
    const auto sHats = eventsOf (sRun, kHat);
    check (sHats.size() > 10, "shuffle: hat events");
    // 「x.x」: 1 拍の 0 と 2/3 の位置 → 差は 2/3 拍と 1/3 拍が交互
    double e1 = 0;
    for (size_t i = 1; i + 0 < sHats.size(); ++i)
    {
        const double expected = (i % 2 == 1 ? 2.0 / 3.0 : 1.0 / 3.0) * 0.5 * sr;
        e1 = std::max (e1, std::fabs (static_cast<double> (sHats[i].sample - sHats[i - 1].sample) - expected));
    }
    std::printf ("shuffle triplet spacing: worst error %.1f samples\n", e1);
    check (e1 <= 2.0, "triplet spacing is even");
}

// FEEL: 楽器ごとのずれが、表のとおりか(DAW に同期して、絶対位置で確かめる)
static void testFeelTiming()
{
    const double sr = 48000.0, bpm = 120.0;
    std::printf ("\nFEEL offsets measured vs expected (DAW sync, 120 bpm, depth 1.0)  [samples]\n");
    // 8 BEAT A: kick は小節の頭(0 拍)と 2 拍目(step 8 = 2 拍)、snare は 1 拍目と 3 拍目(step 4, 12)
    for (int feel = 0; feel < kNumFeels; ++feel)
        for (double depth : { 1.0, 0.5 })
        {
            Params p = cleanParams();
            p.feel = static_cast<float> (feel);
            p.depth = static_cast<float> (depth);
            Engine e;
            setupEngine (e, p, 0, 0, sr);
            // 3.5 拍から再生を始める → 4.0 拍(小節の頭)から先を測る(前ノリの音も取りこぼさない)
            const double startBeat = 3.5;
            const auto run = runEngine (e, 6.0, 128, sr, true, bpm, startBeat);

            double worst = 0;
            int compared = 0;
            for (int t : { static_cast<int> (kKick), static_cast<int> (kSnare), static_cast<int> (kHat) })
            {
                for (const auto& ev : eventsOf (run, t))
                {
                    // 本来の時刻(拍)を、いちばん近い 16 分音符の位置から求める
                    const double beatAt = startBeat + static_cast<double> (ev.sample) / sr * bpm / 60.0;
                    const double offsetBeats = static_cast<double> (feelOffsetBeats (feel, t, static_cast<float> (depth)));
                    const double nominalBeat = std::round ((beatAt - offsetBeats) * 4.0) / 4.0;
                    if (nominalBeat < 4.0 + 1.0e-9) continue;   // 最初の小節の頭(再生開始と重なる分)は除く
                    const double expectedSample = (nominalBeat + offsetBeats - startBeat) * 60.0 / bpm * sr;
                    worst = std::max (worst, std::fabs (static_cast<double> (ev.sample) - expectedSample));
                    ++compared;
                }
            }
            if (depth == 1.0)
                std::printf ("  %-9s snare %+6.1f ms (table %+.3f beat)   worst error %.1f samples over %d events\n",
                             kFeelNames[feel], feelOffsetBeats (feel, kSnare, 1.0f) * 60000.0 / bpm,
                             static_cast<double> (kFeelOffsets[feel][kSnare]), worst, compared);
            check (compared > 20, std::string ("feel: enough events ") + kFeelNames[feel]);
            check (worst <= 2.5, std::string ("feel timing ") + kFeelNames[feel] + (depth == 1.0 ? " depth 1" : " depth 0.5"));
        }

    // LAID BACK: キックは拍の頭、スネアは遅れる(JUST との差)
    {
        auto firstSnare = [&] (int feel)
        {
            Params p = cleanParams(); p.feel = static_cast<float> (feel);
            Engine e; setupEngine (e, p, 0, 0, sr);
            const auto run = runEngine (e, 4.0, 256, sr, true, bpm, 0.0);
            long kick = -1, snare = -1;
            for (const auto& ev : run.events)
            {
                if (ev.track == kKick && ev.sample > 2000 && kick < 0) kick = ev.sample;
                if (ev.track == kSnare && snare < 0) snare = ev.sample;
            }
            return std::pair<long, long> (kick, snare);
        };
        const auto just = firstSnare (1), lazy = firstSnare (3);
        std::printf ("  snare lag LAID BACK vs JUST: %.1f ms (kick %.1f ms)\n",
                     static_cast<double> (lazy.second - just.second) / sr * 1000.0, static_cast<double> (lazy.first - just.first) / sr * 1000.0);
        check (lazy.second - just.second > static_cast<long> (0.030 * sr), "laid back snare is at least 30 ms late");
        check (std::labs (lazy.first - just.first) <= 2, "laid back keeps the kick on the beat");
    }

    // テンポに比例する(遅いテンポほど、ミリ秒では大きくずれる)
    {
        auto snareLag = [&] (double tempo)
        {
            Params p = cleanParams(); p.feel = 3;
            Engine a, b; setupEngine (a, p, 0, 0, sr); p.feel = 1; setupEngine (b, p, 0, 0, sr);
            const auto ra = runEngine (a, 6.0, 256, sr, true, tempo, 0.0), rb = runEngine (b, 6.0, 256, sr, true, tempo, 0.0);
            return static_cast<double> (eventsOf (ra, kSnare)[1].sample - eventsOf (rb, kSnare)[1].sample) / sr * 1000.0;
        };
        const double slow = snareLag (70.0), fast = snareLag (140.0);
        std::printf ("  laid back snare lag: %.1f ms @70 bpm, %.1f ms @140 bpm\n", slow, fast);
        check (std::fabs (slow / fast - 2.0) < 0.05, "lag scales with the beat length");
    }
}

// 小節の長さ(ブロックの大きさ)に依存しない・DAW の開始位置のずれ・SEQ OFF・ミュート
static void testHostBehaviour()
{
    const double sr = 48000.0;
    Params p = cleanParams();
    p.feel = 3; p.depth = 0.8f; p.loose = 0.0f; p.swing = 0.3f;

    std::vector<Ev> reference;
    for (int block : { 32, 37, 64, 480, 1024 })
    {
        Engine e; setupEngine (e, p, 8, 1, sr);   // BOSSA NOVA B
        const auto run = runEngine (e, 8.0, block, sr, true, 90.0, 0.0);
        if (reference.empty()) reference = run.events;
        else
        {
            bool same = run.events.size() == reference.size();
            for (size_t i = 0; same && i < reference.size(); ++i)
                same = run.events[i].track == reference[i].track && std::labs (run.events[i].sample - reference[i].sample) <= 1;
            check (same, "event timing does not depend on block size (" + std::to_string (block) + ")");
        }
    }

    // DAW が、先頭の少しあとの位置から再生を始めても、先頭の拍が抜けない(30ms まで)
    for (double lateMs : { 0.0, 12.0, 25.0 })
    {
        Params q = cleanParams();
        Engine e; setupEngine (e, q, 0, 0, sr);
        const double startBeat = lateMs / 1000.0 * 120.0 / 60.0;
        const auto run = runEngine (e, 1.0, 256, sr, true, 120.0, startBeat);
        const auto kicks = eventsOf (run, kKick);
        check (! kicks.empty() && kicks[0].sample < 100, "first beat is not dropped when the host starts " + std::to_string (static_cast<int> (lateMs)) + " ms late");
    }
    {
        Params q = cleanParams();
        Engine e; setupEngine (e, q, 0, 0, sr);
        const auto run = runEngine (e, 1.0, 256, sr, true, 120.0, 0.08 * 2.0);   // 80ms 遅れ: 先頭は過ぎた
        const auto kicks = eventsOf (run, kKick);
        check (kicks.empty() || kicks[0].sample > 0.2 * sr, "a step that is clearly past is skipped");
    }

    // SEQ SOUND オフ: 音は出ないが、イベント(MIDI 出力・画面)は出続ける
    {
        Params q = cleanParams(); q.seqSound = 0.0f; q.play = 1.0f;
        Engine e; setupEngine (e, q, 0, 0, sr);
        const auto run = runEngine (e, 2.0, 256, sr, false, 0, 0);
        check (run.peak < 1.0e-6f, "SEQ OFF is silent");
        check (run.events.size() > 10, "SEQ OFF still reports events (for MIDI out)");
        e.trigger (kKick, 1.0f);
        const auto manual = runEngine (e, 0.3, 256, sr, false, 0, 0);
        check (manual.peak > 0.05f, "pads still sound with SEQ OFF");
    }

    // ミュート
    {
        Params q = cleanParams(); q.play = 1.0f;
        Engine e; setupEngine (e, q, 0, 0, sr);
        e.setMuteMask (1 << kSnare);
        const auto run = runEngine (e, 3.0, 256, sr, false, 0, 0);
        check (eventsOf (run, kSnare).empty() && ! eventsOf (run, kKick).empty(), "mute silences only that voice");
    }

    // SWING: 裏拍が後ろにずれる
    {
        Params q = cleanParams(); q.swing = 1.0f; q.play = 1.0f; q.tempo = 120.0f;
        Engine e; setupEngine (e, q, 0, 0, sr);
        const auto run = runEngine (e, 2.0, 256, sr, false, 0, 0);
        const auto h = eventsOf (run, kHat);
        // 8 BEAT: hat は偶数ステップ(0, 2, 4...)のみ → SWING は奇数ステップなので hat は動かない
        check (h.size() > 6 && std::labs ((h[2].sample - h[1].sample) - (h[1].sample - h[0].sample)) <= 2, "swing leaves on-beat steps alone");
        Engine e2; setupEngine (e2, q, 1, 1, sr);   // 16 BEAT B: 16 分音符の hat
        const auto run2 = runEngine (e2, 2.0, 256, sr, false, 0, 0);
        const auto h2 = eventsOf (run2, kHat);
        check (h2.size() > 8, "16 beat hats");
        const double d0 = static_cast<double> (h2[1].sample - h2[0].sample), d1 = static_cast<double> (h2[2].sample - h2[1].sample);
        std::printf ("swing 1.0: 16th gaps %.0f / %.0f samples (even = %.0f)\n", d0, d1, 0.125 * sr);
        check (std::fabs (d0 - d1) > 0.1 * sr * 0.125, "swing makes uneven 16ths");
    }

    // 刻みが変わる(リズムを切り替える)ときも途切れない
    {
        Params q = cleanParams(); q.play = 1.0f;
        Engine e; setupEngine (e, q, 0, 0, sr);
        std::vector<float> l (256), r (256);
        bool ok = true;
        for (int i = 0; i < 400; ++i)
        {
            if (i % 40 == 0) { const auto& rr = getRhythm ((i / 40) % kNumRhythms); e.setPattern (toPattern (rr, i % 2), rr.perBeat, rr.length); }
            e.setTransport (0.0, false, 0.0);
            e.beginBlock(); e.render (l.data(), r.data(), 256);
            for (int k = 0; k < 256; ++k) ok = ok && std::isfinite (l[static_cast<size_t> (k)]) && std::fabs (l[static_cast<size_t> (k)]) <= 1.0f;
        }
        check (ok, "switching rhythms while running stays finite");
        check (e.getCurrentStep() >= 0 && e.getCurrentStep() < kNumSteps, "current step in range");
    }
}

// FEEL の効果を数字で見る(画面の説明やデモの確認用)
static void printFeelTable()
{
    std::printf ("\nFEEL table at depth 1.0 (ms) for 90 bpm / 120 bpm\n  %-10s", "");
    for (int t = 0; t < kNumTracks; ++t) std::printf ("%8s", kTrackNames[t]);
    std::printf ("\n");
    for (int f = 0; f < kNumFeels; ++f)
        for (double bpm : { 90.0, 120.0 })
        {
            std::printf ("  %-6s %3.0f ", kFeelNames[f], bpm);
            for (int t = 0; t < kNumTracks; ++t) std::printf ("%8.1f", static_cast<double> (kFeelOffsets[f][t]) * 60000.0 / bpm);
            std::printf ("\n");
        }
}

// ───────────── 聴き比べ用の wav ─────────────
static void mixClick (std::vector<float>& audio, double sr, double bpm, double seconds, long startSample)
{
    // 拍の頭に、小さな「カッ」を重ねる(ずれの基準)
    const double beatLen = 60.0 / bpm * sr;
    for (double t = 0.0; t < seconds * sr; t += beatLen)
    {
        const long at = startSample + static_cast<long>(t);
        for (int i = 0; i < 480; ++i)
        {
            const size_t idx = static_cast<size_t> (at + i) * 2;
            if (idx + 1 >= audio.size()) break;
            const float v = 0.18f * std::sin (kTwoPi * 1800.0f * static_cast<float> (i) / static_cast<float> (sr)) * std::exp (-static_cast<float> (i) / 70.0f);
            audio[idx] += v; audio[idx + 1] += v;
        }
    }
}

static void renderSection (std::vector<float>& out, int rhythm, int variation, Params p, double bars, bool click, double sr = 48000.0)
{
    const auto& r = getRhythm (rhythm);
    p.tempo = r.tempo; p.play = 1.0f;
    Engine e;
    setupEngine (e, p, rhythm, variation, sr);
    const double barSeconds = 60.0 / p.tempo * r.length / r.perBeat;
    // 前ノリで頭が欠けないよう、1 小節ぶん先に走らせてから切り出す
    const auto run = runEngine (e, barSeconds * (bars + 1.0), 256, sr, false, 0, 0, true);
    const size_t skip = static_cast<size_t> (barSeconds * sr) * 2;
    std::vector<float> part (run.audio.begin() + static_cast<long> (skip), run.audio.end());
    if (click) mixClick (part, sr, p.tempo, barSeconds * bars, 0);
    out.insert (out.end(), part.begin(), part.end());
    out.insert (out.end(), static_cast<size_t> (sr * 0.5) * 2, 0.0f);
}

static void writeDemos (const std::string& folder)
{
    const double sr = 48000.0;
    const int soft = 0, dusty = 4;

    for (bool click : { false, true })
    {
        std::vector<float> out;
        for (int rhythm : { 0, 8 })       // 8 BEAT, BOSSA NOVA
            for (int feel : { 1, 0, 2, 3, 4 })   // JUST → AHEAD → BEHIND → LAID BACK → DRAG
            {
                Params p = getKitParams (soft);
                p.feel = static_cast<float> (feel); p.depth = 0.75f; p.loose = 0.15f;
                renderSection (out, rhythm, rhythm == 8 ? 1 : 0, p, 2.0, click);
            }
        writeWav (folder + (click ? "/hidamari_feel_demo_with_click.wav" : "/hidamari_feel_demo.wav"), out, static_cast<int> (sr));
    }

    {   // 内蔵リズムを順番に(A 2 小節 → B 2 小節)
        std::vector<float> out;
        for (int rhythm = 0; rhythm < kNumRhythms; ++rhythm)
        {
            Params p = getKitParams (rhythm % 2 == 0 ? soft : dusty);
            p.feel = 2.0f; p.depth = 0.6f; p.loose = 0.15f;   // ほんの少し後ノリ
            renderSection (out, rhythm, 0, p, 2.0, false);
            renderSection (out, rhythm, 1, p, 2.0, false);
        }
        writeWav (folder + "/hidamari_rhythm_tour.wav", out, static_cast<int> (sr));
    }

    {   // キットの聴き比べ(同じリズムで)
        std::vector<float> out;
        for (int kit = 0; kit < kNumKits; ++kit)
        {
            Params p = getKitParams (kit);
            p.feel = 2.0f; p.depth = 0.6f; p.loose = 0.12f;
            renderSection (out, 8, 1, p, 2.0, false);
        }
        writeWav (folder + "/hidamari_kit_tour.wav", out, static_cast<int> (sr));
    }
    std::printf ("\nwrote demo wavs to %s\n", folder.c_str());
}

int main (int argc, char** argv)
{
    testPresetData();
    testOneShots();
    testAllKitsAndRhythms();
    testSimultaneousAndTail();
    testStepTiming();
    testFeelTiming();
    testHostBehaviour();
    printFeelTable();
    if (argc > 1) writeDemos (argv[1]);

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
