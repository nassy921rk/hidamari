// リズムボックス本体(内蔵リズムの再生 + 音 + あたたかさ・劣化・空間のエフェクト)。
// JUCE に依存しないので、単体でもテストできます。
//
// 「ノリ(FEEL)」の仕組み:
//   各ステップの本来の時刻のすこし前(最大 kMaxEarlyBeats 拍)に、そのステップを「予約」します。
//   予約のとき、楽器ごとの FEEL のずれ(Params.h の kFeelOffsets)・LOOSE のよれを足して、何サンプル後に鳴らすかを決めます。
//   こうすると、前ノリ(拍より少し前に鳴る)も、後ノリ・レイドバック(拍より後ろに鳴る)も、DAW の再生位置にぴったり合ったまま作れます。
#pragma once
#include <array>
#include "Common.h"
#include "../Params.h"
#include "Drums.h"
#include "Effects.h"

namespace hdm
{

class Engine
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = static_cast<float> (newSampleRate);
        kick.prepare (sampleRate);
        snare.prepare (sampleRate);
        hat.prepare (sampleRate, false);
        cymbal.prepare (sampleRate, true, true);
        claves.prepare (sampleRate);
        maracas.prepare (sampleRate);
        conga.prepare (sampleRate);
        bell.prepare (sampleRate);
        crusher.reset();
        tape.prepare (sampleRate);
        echo.prepare (sampleRate);
        reverb.prepare (sampleRate);

        kick.noise.rng.state    = 0x7e95761eu;
        snare.noise.rng.state   = 0xa341316cu;
        hat.rng.state           = 0x2545f491u;
        cymbal.rng.state        = 0x9e3779b9u;
        maracas.noise.rng.state = 0xad90777du;
        conga.noise.rng.state   = 0xc8013ea4u;

        for (auto* s : smoothers()) s->setTime (0.02f, sampleRate);
        for (auto& s : levels) s.setTime (0.01f, sampleRate);

        circuitRelease = 1.0f - std::exp (-1.0f / (0.060f * sampleRate));
        sagAttack = 1.0f - std::exp (-1.0f / (0.004f * sampleRate));
        sagRelease = 1.0f - std::exp (-1.0f / (0.090f * sampleRate));
        dcL.setCutoff (12.0f, sampleRate);
        dcR.a = dcL.a;
        hissLP.setCutoff (7000.0f, sampleRate);
        hissHP.setCutoff (1500.0f, sampleRate);
        bodyL.setCutoff (240.0f, sampleRate);
        bodyR.a = bodyL.a;

        setParams (params);
        snapToParams();
        allSoundOff();
    }

    void setParams (const Params& p)
    {
        params = p;
        sWarm.target   = p.warm;
        sMuffle.target = p.muffle;
        sWobble.target = p.wobble;
        sRot.target    = p.rot;
        sCheap.target  = p.cheap;
        sHiss.target   = p.hiss;
        sDlyFb.target  = p.dlyFb;
        sDlyMix.target = p.dlyMix;
        sRevSize.target = p.revSize;
        sRevMix.target = p.revMix;
        sVolume.target = p.volume;
        echo.time.target = p.dlyTime;

        levels[kKick].target    = p.kickLevel;
        levels[kSnare].target   = p.snareLevel;
        levels[kHat].target     = p.hatLevel;
        levels[kCymbal].target  = p.cymbalLevel;
        levels[kClaves].target  = p.clavesLevel;
        levels[kMaracas].target = p.maracasLevel;
        levels[kConga].target   = p.congaLevel;
        levels[kBell].target    = p.bellLevel;

        for (int t = 0; t < kNumTracks; ++t) setVoice (t);
    }

    // いま鳴らすリズム。perBeat = 1拍あたりのステップ数、length = 1小節のステップ数
    void setPattern (const Pattern& newPattern, int newPerBeat, int newLength)
    {
        pattern = newPattern;
        perBeat = std::min (6, std::max (1, newPerBeat));
        patternLength = std::min (kNumSteps, std::max (1, newLength));
    }

    // ミュート中のトラック(ビットの並びは Track の番号)
    void setMuteMask (int mask) { muteMask = mask; }

    // DAW のテンポ・再生状態・位置(拍の単位)。音の区切りごとの先頭で呼ぶ。
    //   hostPlaying が true のときは DAW の位置にぴったり合わせる。
    //   false でも PLAY が入っていれば、自分の時計(TEMPO つまみ)で動く。
    void setTransport (double bpm, bool hostPlaying, double positionInBeats)
    {
        hostBpm = bpm;

        // 刻みの種類が変わったら、いまの位置を新しい単位に直す
        const double stepsPerBeat = getStepsPerBeat();
        if (stepsPerBeat != lastStepsPerBeat)
        {
            if (running) { pos *= stepsPerBeat / lastStepsPerBeat; resync (pos); }
            lastStepsPerBeat = stepsPerBeat;
        }
        const bool hostRuns = hostPlaying && positionInBeats >= 0.0;
        const bool wantRun = hostRuns || params.play > 0.5f;

        if (! wantRun)
        {
            running = false;
        }
        else if (hostRuns)
        {
            const double hostPos = positionInBeats * getStepsPerBeat();
            if (! running || ! followingHost) resyncAtStart (hostPos);   // 再生を始めた瞬間: 先頭のごくわずかなずれは鳴らす
            else if (std::fabs (pos - hostPos) > 0.05) resync (hostPos);
            running = true;
        }
        else
        {
            if (! running || followingHost) resync (0.0);
            running = true;
        }
        followingHost = hostRuns;
    }

    void snapToParams()
    {
        for (auto* s : smoothers()) s->snap (s->target);
        for (auto& s : levels) s.snap (s.target);
        echo.time.snap (echo.time.target);
    }

    // 1つの音を鳴らす(MIDI のパッド、画面のパッド、内蔵リズムから)
    void trigger (int track, float velocity)
    {
        velocity = clampf (velocity, 0.0f, 1.0f);
        if (inSeq && seqCount < kMaxSeqEvents) seqEvents[static_cast<size_t> (seqCount++)] = { track, velocity, blockPos };
        // SEQ SOUND が切れているときは、MIDI 出力とステップ表示だけを続けて、内蔵の音は鳴らさない
        if (inSeq && params.seqSound < 0.5f) return;
        applyAnalogDrift (track, velocity);
        switch (track)
        {
            case kKick:    kick.trigger (velocity); break;
            case kSnare:   snare.trigger (velocity); break;
            case kHat:     hat.trigger (velocity); cymbal.choke(); break;
            case kCymbal:  cymbal.trigger (velocity); break;
            case kClaves:  claves.trigger (velocity); break;
            case kMaracas: maracas.trigger (velocity); break;
            case kConga:   conga.trigger (velocity); break;
            case kBell:    bell.trigger (velocity); break;
            default: return;
        }
        flash[static_cast<size_t> (track)] = 1.0f;
        ++triggerCount;
    }

    // アナログ回路の「部品のばらつき」: 鳴らすたびに、音程・長さ・強さがほんの少しだけずれる。
    // ずれはゆっくり動く(前の値の影響が残る)ので、ランダムに聞こえず、「人が触れている機械」らしくなる。
    void applyAnalogDrift (int track, float& velocity)
    {
        if (track < 0 || track >= kNumTracks) return;
        float& d = analogDrift[static_cast<size_t> (track)];
        d = 0.80f * d + 0.20f * analogRng.nextBipolar();      // -1〜+1 のゆっくりした値
        velocity = clampf (velocity * (1.0f + 0.035f * d), 0.0f, 1.0f);
        setVoice (track);
    }

    // 楽器ひとつぶんの「音程・長さ」を、いまのつまみ + アナログのずれで決める
    void setVoice (int track)
    {
        const float d = analogDrift[static_cast<size_t> (track)];
        const float t = 0.012f * d;                             // 音程(つまみの 1.2% ぶん)
        const float dc = 1.0f + 0.04f * d;                      // 長さ(±4%)
        const auto& p = params;
        const auto tn = [t] (float v) { return clampf (v + t, 0.0f, 1.0f); };
        const auto dn = [dc] (float v) { return clampf (v * dc, 0.0f, 1.0f); };
        switch (track)
        {
            case kKick:    kick.set (tn (p.kickTune), dn (p.kickDecay)); break;
            case kSnare:   snare.set (tn (p.snareTune), dn (p.snareDecay)); break;
            case kHat:     hat.set (tn (p.hatTune), dn (p.hatDecay)); break;
            case kCymbal:  cymbal.set (tn (p.cymbalTune), dn (p.cymbalDecay)); break;
            case kClaves:  claves.set (tn (p.clavesTune), dn (p.clavesDecay)); break;
            case kMaracas: maracas.set (tn (p.maracasTune), dn (p.maracasDecay)); break;
            case kConga:   conga.set (tn (p.congaTune), dn (p.congaDecay)); break;
            case kBell:    bell.set (tn (p.bellTune), dn (p.bellDecay)); break;
            default: break;
        }
    }

    void allSoundOff()
    {
        kick.silence(); snare.silence(); hat.silence(); cymbal.silence();
        claves.silence(); maracas.silence(); conga.silence(); bell.silence();
        sag = 0.0f;
        pendingCount = 0;
        crusher.reset(); tape.reset(); echo.reset(); reverb.reset();
        dcL.reset(); dcR.reset(); hissLP.reset(); hissHP.reset();
        muffleL1.reset(); muffleL2.reset(); muffleR1.reset(); muffleR2.reset();
        bodyL.reset(); bodyR.reset(); warmLpL.reset(); warmLpR.reset();
        pop = 0.0f;
        activity = 0.0f;
        running = false;
        currentStep = -1;
    }

    // 画面表示用: いま鳴っているステップ(止まっていれば -1)と、各トラックの光り
    int getCurrentStep() const { return currentStep; }
    float getFlash (int track) const { return flash[static_cast<size_t> (track)]; }

    // left / right に上書きで書き込む
    void render (float* left, float* right, int numSamples)
    {
        const float releaseActivity = 1.0f - std::exp (-1.0f / (1.2f * sampleRate));
        const float flashFall = std::exp (-1.0f / (0.12f * sampleRate));

        for (int n = 0; n < numSamples; ++n)
        {
            inSeq = true;
            tickSequencer();
            tickPending();
            inSeq = false;
            ++blockPos;

            float lv[kNumTracks];
            for (int t = 0; t < kNumTracks; ++t) lv[t] = levels[static_cast<size_t> (t)].next();

            // 音を足し合わせる(楽器ごとに少しだけ左右にずらす)
            float l = 0.0f, r = 0.0f;
            const auto add = [&] (float x, float pan)
            {
                l += x * (1.0f - std::max (0.0f, pan));
                r += x * (1.0f - std::max (0.0f, -pan));
            };
            add (kick.next()    * lv[kKick],     0.0f);
            add (snare.next()   * lv[kSnare],    0.06f);
            add (hat.next()     * lv[kHat],      0.22f);
            add (cymbal.next()  * lv[kCymbal],  -0.26f);
            add (claves.next()  * lv[kClaves],   0.30f);
            add (maracas.next() * lv[kMaracas], -0.32f);
            add (conga.next()   * lv[kConga],    0.16f);
            add (bell.next()    * lv[kBell],    -0.14f);
            l *= 0.62f;
            r *= 0.62f;

            // 電源の沈み: たくさん・大きく鳴ると、電源の電圧が少し下がって、全体がわずかにへこむ(すぐ戻る)
            {
                const float level = std::max (std::fabs (l), std::fabs (r));
                sag += (level > sag ? sagAttack : sagRelease) * (level - sag);
                const float duck = 1.0f - 0.22f * clampf (sag * 1.6f, 0.0f, 1.0f);
                l *= duck;
                r *= duck;
            }

            const bool playing = running || kick.active() || snare.active() || hat.active() || cymbal.active()
                                 || claves.active() || maracas.active() || conga.active() || bell.active();

            // WARM: 低い音に厚みを足し、角を丸くして、高い音をやわらかくする(真空管・古いトランジスタの回路のような丸み)
            const float warm = sWarm.next();
            l += bodyL.process (l) * 0.55f * warm;
            r += bodyR.process (r) * 0.55f * warm;
            const float warmDrive = 1.0f + 1.5f * warm;
            l = softClip (l * warmDrive) / (1.0f + 0.35f * warm);
            r = softClip (r * warmDrive) / (1.0f + 0.35f * warm);
            warmLpL.setCutoff (16500.0f * std::pow (0.34f, warm), sampleRate);
            warmLpR.a = warmLpL.a;
            l = warmLpL.process (l);
            r = warmLpR.process (r);

            const float wobble = sWobble.next();
            const float rot    = sRot.next();
            const float cheap  = sCheap.next();

            // ROT: 少しずつ歪ませる
            const float drive = 1.0f + 2.5f * rot;
            l = softClip (l * drive) / (1.0f + 0.6f * rot);
            r = softClip (r * drive) / (1.0f + 0.6f * rot);

            crusher.process (l, r, cheap, sampleRate);
            tape.process (l, r, wobble, rot, sampleRate);

            // MUFFLE: 布をかぶせたようなこもり(2段)
            const float cutoff = sMuffle.next();
            muffleL1.setCutoff (cutoff, sampleRate);
            muffleL2.a = muffleR1.a = muffleR2.a = muffleL1.a;
            l = muffleL2.process (muffleL1.process (l));
            r = muffleR2.process (muffleR1.process (r));

            // HISS: 鳴っている間と直後だけ乗る砂嵐と、ときどきのプチッという音
            if (playing) activity += 0.002f * (1.0f - activity);
            else         activity = flush (activity - releaseActivity * activity);
            const float hissAmount = sHiss.next();
            float h = hissLP.process (hissRng.nextBipolar());
            h -= hissHP.process (h);
            if (hissRng.next01() < hissAmount * 0.0004f) pop = 0.5f + 0.5f * hissRng.next01();
            h = h * 0.06f + pop * (hissRng.next01() > 0.5f ? 0.05f : -0.05f);
            pop = flush (pop * 0.55f);
            h *= hissAmount * activity;
            const bool voices = kick.active() || snare.active() || hat.active() || cymbal.active() || claves.active() || maracas.active() || conga.active() || bell.active();
            circuitAct += voices ? 0.01f * (1.0f - circuitAct) : -circuitRelease * circuitAct;
            circuitAct = flush (circuitAct);
            h += circuitNoise.nextBipolar() * 0.0004f * circuitAct;     // 回路の底にある、ごく小さな雑音(音が鳴っている間だけ。HISS を 0 にしても残る)
            l += h;
            r += h;

            echo.process (l, r, sDlyFb.next(), sDlyMix.next(), sampleRate);
            reverb.process (l, r, sRevSize.next(), sRevMix.next());

            l -= dcL.process (l);
            r -= dcR.process (r);

            const float vol = sVolume.next();
            const float gain = vol * vol * 2.4f;
            left[n]  = softClip (l * gain);
            right[n] = softClip (r * gain);

            for (auto& f : flash) f = flush (f * flashFall);
        }
    }

    // MIDI 出力用: 内蔵リズムが鳴らした音(パッドや MIDI 入力の音は含まない)を、ブロックごとに集める
    struct SeqEvent { int track; float velocity; int sample; };
    static constexpr int kMaxSeqEvents = 256;
    void beginBlock() { seqCount = 0; blockPos = 0; }
    int getSeqEventCount() const { return seqCount; }
    const SeqEvent& getSeqEvent (int i) const { return seqEvents[static_cast<size_t> (i)]; }

    bool isRunning() const { return running; }
    std::uint64_t getTriggerCount() const { return triggerCount; }

    int getNumActiveVoices() const
    {
        return (kick.active() ? 1 : 0) + (snare.active() ? 1 : 0) + (hat.active() ? 1 : 0) + (cymbal.active() ? 1 : 0)
             + (claves.active() ? 1 : 0) + (maracas.active() ? 1 : 0) + (conga.active() ? 1 : 0) + (bell.active() ? 1 : 0);
    }

    // 1小節のステップ数と、1拍あたりのステップ数(画面・MIDI 書き出し・テスト用)
    int getLength() const { return patternLength; }
    double getStepsPerBeat() const { return static_cast<double> (perBeat); }

    // n 番目のステップが鳴る時刻(ステップの単位)。奇数番目(裏)を SWING だけ後ろにずらす
    double stepTime (long long n) const
    {
        return static_cast<double> (n) + ((n & 1) != 0 ? static_cast<double> (params.swing) * (1.0 / 3.0) : 0.0);
    }

private:
    double currentBpm() const
    {
        const double bpm = (followingHost && hostBpm > 0.0) ? hostBpm : static_cast<double> (params.tempo);
        return std::max (20.0, bpm);
    }

    // 再生の開始時。DAW は最初のブロックの位置をほんの少しずらして伝えることがある。
    // 30ミリ秒までのずれなら、「もう過ぎた」とせずにそのステップを鳴らす(先頭の拍が抜けないように)
    void resyncAtStart (double position)
    {
        const double bpm = hostBpm > 0.0 ? hostBpm : static_cast<double> (params.tempo);
        const double tolerance = 0.030 * bpm / 60.0 * getStepsPerBeat();
        pos = position;
        nextStep = static_cast<long long> (std::floor (position));
        if (stepTime (nextStep) < position - tolerance) ++nextStep;
    }

    void resync (double position)
    {
        pos = position;
        nextStep = static_cast<long long> (std::floor (position));
        if (stepTime (nextStep) < position - 1.0e-9) ++nextStep;
    }

    void tickSequencer()
    {
        if (! running) { currentStep = -1; return; }

        pos += currentBpm() / 60.0 * getStepsPerBeat() / static_cast<double> (sampleRate);

        // 前ノリのために、本来の時刻の少し前から予約する
        const double horizon = static_cast<double> (kMaxEarlyBeats) * getStepsPerBeat();
        while (pos + horizon >= stepTime (nextStep))
        {
            scheduleStep (nextStep);
            ++nextStep;
        }
    }

    // n 番目のステップの音を、FEEL・LOOSE のずれを足して予約する
    void scheduleStep (long long n)
    {
        const int length = getLength();
        const int index = static_cast<int> (((n % length) + length) % length);
        currentStep = index;

        const double spb = getStepsPerBeat();
        const double stepsPerSample = currentBpm() / 60.0 * spb / static_cast<double> (sampleRate);
        const double untilStep = stepTime (n) - pos;   // いまから、このステップ本来の時刻までのステップ数(過ぎていればマイナス)
        const int feel = std::min (kNumFeels - 1, std::max (0, static_cast<int> (params.feel + 0.5f)));
        const float depth = clampf (params.depth, 0.0f, 1.0f);

        for (int t = 0; t < kNumTracks; ++t)
        {
            const int level = std::min<int> (3, pattern[static_cast<size_t> (t)][static_cast<size_t> (index)]);
            if (level <= 0 || ((muteMask >> t) & 1) != 0) continue;

            float velocity = kStepVelocity[level];

            // FEEL: 楽器ごとの、拍からのずれ(1拍の何分の何か → ステップ → サンプル)
            const double offsetSteps = static_cast<double> (feelOffsetBeats (feel, t, depth)) * spb;
            int delay = static_cast<int> (std::llround ((untilStep + offsetSteps) / stepsPerSample));

            if (params.loose > 0.001f)
            {
                // LOOSE: 人が叩いたように、少し遅れて、少し強さがばらつく
                delay += static_cast<int> (looseRng.next01() * params.loose * 0.035f * sampleRate);
                velocity *= 1.0f - params.loose * 0.45f * looseRng.next01();
            }

            if (delay <= 0 || pendingCount >= kMaxPending) trigger (t, velocity);
            else pending[static_cast<size_t> (pendingCount++)] = { t, velocity, delay };
        }
    }

    void tickPending()
    {
        for (int i = 0; i < pendingCount;)
        {
            auto& p = pending[static_cast<size_t> (i)];
            if (--p.delay <= 0)
            {
                trigger (p.track, p.velocity);
                p = pending[static_cast<size_t> (--pendingCount)];
            }
            else ++i;
        }
    }

    std::array<Smooth*, 11> smoothers()
    {
        return { &sWarm, &sMuffle, &sWobble, &sRot, &sCheap, &sHiss, &sDlyFb, &sDlyMix, &sRevSize, &sRevMix, &sVolume };
    }

    struct Pending { int track; float velocity; int delay; };
    static constexpr int kMaxPending = 96;

    float sampleRate = 44100.0f;
    Params params;
    Pattern pattern {};
    int perBeat = 4, patternLength = 16;
    int muteMask = 0;

    // 内蔵リズム
    bool running = false, followingHost = false;
    double pos = 0.0, hostBpm = 0.0, lastStepsPerBeat = 4.0;
    long long nextStep = 0;
    int currentStep = -1;
    std::array<Pending, kMaxPending> pending {};
    int pendingCount = 0;
    Random looseRng;
    Random analogRng, circuitNoise;
    float circuitAct = 0.0f, circuitRelease = 0.0005f;
    float sag = 0.0f, sagAttack = 0.01f, sagRelease = 0.0003f;
    std::array<float, kNumTracks> analogDrift {};
    std::uint64_t triggerCount = 0;
    std::array<SeqEvent, kMaxSeqEvents> seqEvents {};
    int seqCount = 0, blockPos = 0;
    bool inSeq = false;

    Kick kick;
    Snare snare;
    Hat hat, cymbal;
    Claves claves;
    Maracas maracas;
    Conga conga;
    Bell bell;
    std::array<Smooth, kNumTracks> levels;
    std::array<float, kNumTracks> flash {};

    Smooth sWarm, sMuffle, sWobble, sRot, sCheap, sHiss, sDlyFb, sDlyMix, sRevSize, sRevMix, sVolume;
    Crusher crusher;
    Tape tape;
    Echo echo;
    Reverb reverb;
    Random hissRng;
    float activity = 0.0f, pop = 0.0f;
    OnePoleLP dcL, dcR, hissLP, hissHP, muffleL1, muffleL2, muffleR1, muffleR2, bodyL, bodyR, warmLpL, warmLpR;
};

} // namespace hdm
