// 楽器の音。サンプル(録音)は使わず、すべて計算で作ります。JUCE には依存しません。
//   昔のアナログ・リズムボックス(Korg KR-55 / Boss DR-110 などの回路の考え方)を手本にしています。
//     ・キック・スネア・コンガ・クラベス: パルスで叩くと短く鳴る「共振回路」(ブリッジド T)。
//       強く鳴るほど音程が少しだけ上がり(ダイオード)、波形は少し偏ってひずむ。
//     ・ハット・シンバル・カウベル: 周波数がばらばらな矩形波を重ねた「金属の音」を、帯域フィルターに通す。
//       部品の誤差(±5%)で周波数がずれていることも、音の一部にしています。
//   どの音も set(...) で「音程・長さ」を決め、trigger(強さ) で鳴らし、next() で1サンプルずつ取り出します。
//   tune / decay は 0〜1 のつまみの値です。
#pragma once
#include "Common.h"

namespace hdm
{

// 指数的に消えていく音量の包み
struct Decay
{
    float v = 0.0f, coeff = 0.999f;

    void setTau (float seconds, float sampleRate) { coeff = std::exp (-1.0f / (std::max (seconds, 0.0005f) * sampleRate)); }
    void trigger (float amount = 1.0f) { v = amount; }
    float next() { const float out = v; v = flush (v * coeff); return out; }
    bool active() const { return v > 1.0e-4f; }
};

// 鳴り始めの短い立ち上がり(0 → 1 に直線で上がる)
struct Rise
{
    float v = 1.0f, inc = 1.0f;

    void setTime (float seconds, float sampleRate) { inc = 1.0f / std::max (1.0f, seconds * sampleRate); }
    void trigger() { v = 0.0f; }
    float next() { const float out = v; v = std::min (1.0f, v + inc); return out; }
};

// 帯域を絞った雑音(スネア・マラカス・コンガの材料)
struct NoiseBand
{
    Random rng;
    OnePoleLP lo, hi;

    void set (float highpassHz, float lowpassHz, float sampleRate)
    {
        hi.setCutoff (highpassHz, sampleRate);
        lo.setCutoff (lowpassHz, sampleRate);
    }

    float next()
    {
        const float x = lo.process (rng.nextBipolar());
        return x - hi.process (x);
    }
    void reset() { lo.reset(); hi.reset(); }
};

// 三角波(正弦波より少しだけ倍音がある、丸い波)
inline float triangle (float phase) { return 4.0f * std::fabs (phase - 0.5f) - 1.0f; }

// ───────── 回路の部品 ─────────

// 共振回路(ブリッジド T のような、叩くと減衰しながら鳴る回路)。
//   叩くパルスは半円形のなめらかな山で、幅は「周期の約 1/4」(長くても 2.5 ミリ秒)。
//   振幅が大きいほど周波数が少し上がる(ダイオードが効くため)。
struct Resonator
{
    float low = 0.0f, band = 0.0f, fc = 100.0f, q = 0.05f, pitchUp = 0.0f, norm = 1.0f, sr = 44100.0f;
    int pulseLen = 1, pulsePos = -1;
    float pulseAmp = 1.0f;

    void setup (float freq, float tauSeconds, float pitchUpAmount, float sampleRate)
    {
        sr = sampleRate;
        fc = clampf (freq, 20.0f, sampleRate / 6.0f);
        q = 1.0f / std::max (2.0f, kPi * fc * tauSeconds);       // 減衰の強さ(Q の逆数)。tau = Q / (π fc)
        pitchUp = pitchUpAmount;
    }

    void trigger (float velocity)
    {
        const float f = 2.0f * std::sin (kPi * fc / sr);
        pulseLen = std::max (3, static_cast<int> (std::min (0.0025f * sr, 0.25f * sr / fc)));
        pulseAmp = velocity / std::max (1.0e-4f, f * 2.0f * static_cast<float> (pulseLen) / kPi);   // 山の面積から、ほぼ 1 の振幅になるように
        pulsePos = 0;
    }

    // in: 外から入れる信号(段をつなぐとき)。叩くパルスは自分で足す
    float process (float in = 0.0f)
    {
        float x = in;
        if (pulsePos >= 0)
        {
            x += pulseAmp * std::sin (kPi * static_cast<float> (pulsePos) / static_cast<float> (pulseLen));
            if (++pulsePos >= pulseLen) pulsePos = -1;
        }
        const float fe = fc * (1.0f + pitchUp * std::min (1.0f, std::fabs (band) * norm));
        const float f = 2.0f * std::sin (kPi * std::min (fe, sr / 6.0f) / sr);
        low = flush (low + f * band);
        const float high = x - low - q * band;
        band = flush (band + f * high);
        return band;
    }

    void reset() { low = band = 0.0f; pulsePos = -1; }
};

// 偏ったひずみ(回路のバイアスのずれで、偶数次の倍音が足される)
inline float asymClip (float x, float bias) { return softClip (x + bias) - softClip (bias); }

// 金属の音の元: 6個の矩形波(部品の誤差でずれた周波数)を2つずつ掛け合わせて(XOR)足す。4倍の細かさで作って平均する。
struct RingGen
{
    float phase[6] = {};
    float freq[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    float baseFreq[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    float sr = 44100.0f, scale = 1.0f;

    void prepare (float sampleRate, std::uint32_t seed)
    {
        sr = sampleRate;
        Random r; r.state = seed;
        for (int i = 0; i < 6; ++i)
        {
            baseFreq[i] *= 1.0f + 0.05f * r.nextBipolar();       // ±5% の部品誤差
            phase[i] = r.next01();
        }
        setScale (1.0f);
    }
    void setScale (float s) { scale = s; for (int i = 0; i < 6; ++i) freq[i] = baseFreq[i] * s; }

    float next()
    {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k)
        {
            float sq[6];
            for (int i = 0; i < 6; ++i)
            {
                phase[i] += freq[i] / (sr * 4.0f);
                phase[i] -= std::floor (phase[i]);
                sq[i] = phase[i] < 0.5f ? 1.0f : -1.0f;
            }
            sum += sq[0] * sq[1] + sq[2] * sq[3] + sq[4] * sq[5] + 0.35f * (sq[0] + sq[2] + sq[4]);
        }
        return sum * 0.25f * 0.36f;
    }
};

// 帯域フィルター(ブリッジド T の帯域通過に近い)。出力は中心でほぼ 1 倍
struct BandFilter
{
    float low = 0.0f, band = 0.0f, f = 0.1f, q = 0.4f;
    void set (float hz, float Q, float sampleRate) { f = 2.0f * std::sin (kPi * std::min (hz, sampleRate / 6.0f) / sampleRate); q = 1.0f / Q; }
    float process (float in)
    {
        low = flush (low + f * band);
        const float high = in - low - q * band;
        band = flush (band + f * high);
        return band * q;
    }
    void reset() { low = band = 0.0f; }
};

// ── KICK: 共振回路を叩いた、丸い低音。低い音ほど長く鳴る ──
struct Kick
{
    float vel = 1.0f, sr = 44100.0f, whackAmp = 0.0f;
    Decay amp, thump;
    Rise rise;
    Resonator res;
    NoiseBand noise;

    void prepare (float sampleRate) { sr = sampleRate; noise.set (200.0f, 1200.0f, sr); rise.setTime (0.0015f, sr); res.norm = 1.0f; }

    void set (float tune, float decay)
    {
        const float f0 = 44.0f + 30.0f * tune;
        const float tau = (0.050f + 0.115f * decay) * std::sqrt (60.0f / f0);      // 音程と長さが連動する
        res.setup (f0, tau, 0.40f, sr);
        amp.setTau (tau, sr);
        thump.setTau (0.004f, sr);
    }

    void trigger (float velocity)
    {
        vel = velocity;
        res.trigger (1.0f);
        amp.trigger (1.0f);
        thump.trigger (1.0f);
        rise.trigger();
    }

    bool active() const { return amp.active(); }
    void silence() { amp.v = thump.v = 0.0f; res.reset(); noise.reset(); }

    float next()
    {
        const float body = res.process();
        const float a = amp.next();
        (void) a;
        const float out = asymClip (body * 1.25f, 0.10f) * 0.78f + noise.next() * thump.next() * 0.05f;
        return out * rise.next() * vel;
    }
};

// ── SNARE: 2つの共振(胴)+ 短い雑音の「パシッ」。叩きの信号が直接少し混ざる ──
struct Snare
{
    float vel = 1.0f, sr = 44100.0f;
    Decay bodyAmp, noiseAmp;
    Rise rise;
    Resonator r1, r2;
    NoiseBand noise;

    void prepare (float sampleRate) { sr = sampleRate; rise.setTime (0.0008f, sr); }

    void set (float tune, float decay)
    {
        const float f = 172.0f + 80.0f * tune;
        const float tau = 0.030f + 0.050f * decay;
        r1.setup (f, tau, 0.45f, sr);
        r2.setup (f * 1.83f, tau * 0.7f, 0.30f, sr);
        bodyAmp.setTau (tau, sr);
        noiseAmp.setTau (0.040f + 0.120f * decay, sr);
        noise.set (700.0f + 350.0f * tune, 2900.0f + 800.0f * tune, sr);
    }

    void trigger (float velocity)
    {
        vel = velocity;
        r1.trigger (1.0f);
        r2.trigger (0.8f);
        bodyAmp.trigger (1.0f);
        noiseAmp.trigger (1.0f);
        rise.trigger();
    }

    bool active() const { return bodyAmp.active() || noiseAmp.active(); }
    void silence() { bodyAmp.v = noiseAmp.v = 0.0f; r1.reset(); r2.reset(); noise.reset(); }

    float next()
    {
        const float body = asymClip ((r1.process() + 0.42f * r2.process()) * 1.2f, 0.06f);
        bodyAmp.next();
        const float snap = noise.next() * noiseAmp.next();
        return (body * 0.70f + snap * 1.45f) * rise.next() * vel;
    }
};

// ── HAT / CYMBAL: 金属の音の元を帯域フィルターに通し、2段の減衰をかける ──
//   closed hat: 短く(約 80 ミリ秒)、open hat: 長く。closed が鳴ると open はすぐ止まる。
//   cymbal: 「チン」(高い帯域・短い)+ 「ジャーン」(低い帯域・長い)
struct Hat
{
    float vel = 1.0f, sr = 44100.0f;
    Decay amp;
    Rise rise;
    RingGen ring;
    BandFilter hiBand, loBand;
    OnePoleLP hp, lp;
    Random rng;
    bool open = false, cymbal = false, choked = false;
    float chokeGain = 1.0f;

    void prepare (float sampleRate, bool isOpen, bool isCymbal = false)
    {
        sr = sampleRate; open = isOpen; cymbal = isCymbal;
        rise.setTime (isOpen ? 0.0015f : 0.0008f, sr);
        ring.prepare (sr, isCymbal ? 0x51ed270bu : 0x2f6b4c1du);
    }

    void set (float tune, float decay)
    {
        ring.setScale (0.80f + 0.35f * tune);
        hiBand.set (cymbal ? 5400.0f : 5000.0f + 1500.0f * tune, cymbal ? 2.5f : 2.2f, sr);
        loBand.set (3000.0f + 600.0f * tune, 2.2f, sr);
        hp.setCutoff (cymbal ? 1800.0f : 2800.0f, sr);
        lp.setCutoff (open || cymbal ? 6800.0f : 6200.0f, sr);
        const float tau = open ? 0.07f + 0.30f * decay : 0.008f + 0.045f * decay;
        amp.setTau (tau, sr);
    }

    void trigger (float velocity)
    {
        vel = velocity;
        choked = false;
        chokeGain = 1.0f;
        amp.trigger (1.0f);
        rise.trigger();
    }

    // 閉じたハットが鳴ったら、開いたハットはすぐ止まる
    void choke() { choked = true; }

    bool active() const { return amp.active() && chokeGain > 1.0e-3f; }
    void silence() { amp.v = 0.0f; hiBand.reset(); loBand.reset(); hp.reset(); lp.reset(); }

    float next()
    {
        const float v = amp.next();
        float x = ring.next() + 0.10f * rng.nextBipolar();
        float y;
        if (cymbal)
        {
            const float ting = hiBand.process (x) * v * v;          // 速く消える
            const float body = loBand.process (x) * v;              // ゆっくり消える
            y = ting * 0.9f + body * 0.8f;
        }
        else
            y = hiBand.process (x) * v * (0.45f + 0.55f * v) * 1.8f;  // 2段の減衰(最初に大きく落ちて、あとは細く残る)
        y -= hp.process (y);
        y = lp.process (y);
        if (choked) chokeGain = flush (chokeGain * std::exp (-1.0f / (0.004f * sr)));
        return y * chokeGain * rise.next() * vel * (cymbal ? 1.1f : 1.0f);
    }
};

// ── CLAVES: 同じ共振回路を2段つなぎ、約 25 ミリ秒の「コッ」。小さな信号は切り捨てる(ダイオード) ──
struct Claves
{
    float vel = 1.0f, sr = 44100.0f, q2 = 0.1f;
    Decay amp, amp2;
    Rise rise;
    Resonator r1, r2;

    void prepare (float sampleRate) { sr = sampleRate; rise.setTime (0.0008f, sr); }

    void set (float tune, float decay)
    {
        const float f0 = 1350.0f + 1100.0f * tune;
        const float tau = 0.007f + 0.016f * decay;
        r1.setup (f0, tau, 0.05f, sr);
        r2.setup (f0 * 1.01f, tau, 0.0f, sr);
        q2 = r2.q;
        amp.setTau (0.010f + 0.035f * decay, sr);
        amp2.setTau (0.006f + 0.016f * decay, sr);
    }

    void trigger (float velocity)
    {
        vel = velocity;
        r1.trigger (1.0f);
        amp.trigger (1.0f);
        amp2.trigger (1.0f);
        rise.trigger();
    }

    bool active() const { return amp.active(); }
    void silence() { amp.v = amp2.v = 0.0f; r1.reset(); r2.reset(); }

    float next()
    {
        amp.next(); amp2.next();
        const float stage1 = r1.process();
        float y = r2.process (stage1 * 0.5f) * q2 * 2.0f;
        const float dead = 0.015f;                                          // 小さな信号を切り捨てる
        y = y > dead ? y - dead : (y < -dead ? y + dead : 0.0f);
        return softClip (y * 2.9f) * rise.next() * vel * 0.90f;
    }
};

// ── MARACAS: やわらかく始まって、さっと消える雑音 ──
struct Maracas
{
    float vel = 1.0f, sr = 44100.0f;
    Decay amp;
    Rise rise;
    NoiseBand noise;

    void prepare (float sampleRate) { sr = sampleRate; rise.setTime (0.008f, sr); }

    void set (float tune, float decay)
    {
        noise.set (2200.0f + 1600.0f * tune, 5200.0f + 1800.0f * tune, sr);
        amp.setTau (0.022f + 0.075f * decay, sr);
    }

    void trigger (float velocity) { vel = velocity; amp.trigger (1.0f); rise.trigger(); }
    bool active() const { return amp.active(); }
    void silence() { amp.v = 0.0f; noise.reset(); }

    float next() { return noise.next() * amp.next() * rise.next() * vel * 2.0f; }
};

// ── CONGA: 共振回路 + 指の「カチッ」(赤みのある雑音のごく短い一吹き) ──
struct Conga
{
    float vel = 1.0f, sr = 44100.0f;
    Decay amp, slap;
    Rise rise;
    Resonator res;
    NoiseBand noise;

    void prepare (float sampleRate) { sr = sampleRate; noise.set (1100.0f, 3200.0f, sr); rise.setTime (0.0009f, sr); }

    void set (float tune, float decay)
    {
        const float f0 = 165.0f + 160.0f * tune;
        const float tau = 0.040f + 0.100f * decay;
        res.setup (f0, tau, 0.35f, sr);
        amp.setTau (tau, sr);
        slap.setTau (0.003f, sr);
    }

    void trigger (float velocity)
    {
        vel = velocity;
        res.trigger (1.0f);
        amp.trigger (1.0f);
        slap.trigger (1.0f);
        rise.trigger();
    }

    bool active() const { return amp.active(); }
    void silence() { amp.v = slap.v = 0.0f; res.reset(); noise.reset(); }

    float next()
    {
        amp.next();
        const float body = asymClip (res.process() * 1.15f, 0.05f);
        const float out = body * 0.85f + noise.next() * slap.next() * (0.08f + 0.16f * vel);
        return out * rise.next() * vel;
    }
};

// ── BELL(カウベル): 2つの矩形波(540 : 800 に近い比)をぶつけた、丸い金属 ──
struct Bell
{
    float phase[2] = {};
    float freq[2] = { 540.0f, 800.0f };
    float detune[2] = { 1.0f, 1.0f };
    float vel = 1.0f, sr = 44100.0f;
    Decay amp, ping;
    Rise rise;
    OnePoleLP hp, lp;

    void prepare (float sampleRate)
    {
        sr = sampleRate; rise.setTime (0.0006f, sr); hp.setCutoff (380.0f, sr); lp.setCutoff (2600.0f, sr);
        Random r; r.state = 0x6d2b79f5u;
        detune[0] = 1.0f + 0.03f * r.nextBipolar();     // 部品の誤差
        detune[1] = 1.0f + 0.03f * r.nextBipolar();
    }

    void set (float tune, float decay)
    {
        freq[0] = 440.0f * (0.85f + 0.60f * tune) * detune[0];
        freq[1] = freq[0] * 1.4815f * detune[1];
        amp.setTau (0.040f + 0.200f * decay, sr);
        ping.setTau (0.012f, sr);
    }

    void trigger (float velocity)
    {
        vel = velocity;
        phase[0] = phase[1] = 0.0f;
        amp.trigger (1.0f);
        ping.trigger (1.0f);
        rise.trigger();
    }

    bool active() const { return amp.active(); }
    void silence() { amp.v = ping.v = 0.0f; hp.reset(); lp.reset(); }

    float next()
    {
        float x = 0.0f;
        for (int k = 0; k < 4; ++k)                      // 4倍の細かさで作って平均(矩形波のノイズ折り返しを減らす)
        {
            for (int i = 0; i < 2; ++i)
            {
                phase[i] += freq[i] / (sr * 4.0f);
                phase[i] -= std::floor (phase[i]);
                x += phase[i] < 0.5f ? 1.0f : -1.0f;
            }
        }
        x *= 0.125f;
        x -= hp.process (x);
        x = lp.process (x);
        const float a = amp.next(), p = ping.next();
        return x * (a * 0.8f + p * 0.5f) * rise.next() * vel * 0.72f;
    }
};

} // namespace hdm
