// 最初から入っている「内蔵リズム」(16種 × A/B)と「キット」(音色セット)。
// 数字や記号を書き換えれば自分用になります。
//   ※ リズムの中身は、各ジャンルの典型的な型を参考に Claude が作った創作です(正確な再現ではありません)。
#pragma once
#include "Params.h"

namespace hdm
{

// ───────────── 内蔵リズム ─────────────
// 1行 = 1楽器(並びは kTrackNames: kick, snare, hat, cymbal, claves, maracas, conga, bell)。
// 文字: '.'=なし  'o'=弱い  'x'=ふつう  'X'=アクセント。空白は読み飛ばす(拍ごとの区切りに使えます)。
// perBeat = 1拍(4分音符)あたりのステップ数(4=16分音符、3=3連の8分、2=8分)、length = 1小節のステップ数(最大16)。
struct Rhythm
{
    const char* name;
    int perBeat;
    int length;
    float tempo;
    const char* a[kNumTracks];
    const char* b[kNumTracks];
};

inline constexpr int kNumRhythms = 16;

inline const Rhythm& getRhythm (int index)
{
    static const Rhythm rhythms[kNumRhythms] =
    {
        // ───────── 上段: BEAT(拍がはっきりしたもの) ─────────
        { "8 BEAT", 4, 16, 96.0f,
          { "X... .... x.x. ....",     // kick
            ".... x... .... x...",     // snare
            "x.o. x.o. x.o. x.o.",     // hat
            ".... .... .... ....",     // cymbal
            ".... .... .... ....",     // claves
            ".... .... .... ....",     // maracas
            ".... .... .... ....",     // conga
            ".... .... .... ...." },   // bell
          { "X... ..x. x.x. ..x.",
            ".... x... .... x..o",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ..x.",
            ".... .... .... ....",
            ".o.o .o.o .o.o .o.o",
            ".... .... .... ....",
            ".... .... .... ...." } },

        { "16 BEAT", 4, 16, 92.0f,
          { "X..x ..x. ..x. ....",
            ".... x... .... x..o",
            "xoxo xoxo xoxo xoxo",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "X..x ..x. x.x. ..x.",
            ".o.. x..o .o.. x.o.",
            "xoxo xoxo xoxo xoxx",
            ".... .... .... ..x.",
            ".... .... .... ....",
            "o.o. o.o. o.o. o.o.",
            ".... .... ..x. ....",
            ".... .... .... ...." } },

        { "SLOW ROCK", 3, 12, 66.0f,
          { "X.. ... x.. ...",
            "... x.. ... x..",
            "xoo xoo xoo xoo",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ..." },
          { "X.. ... x.x ...",
            "... x.. ... x.o",
            "xoo xox xoo xox",
            "... ... ... ..x",
            "... ... ..x ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ..." } },

        { "SHUFFLE", 3, 12, 104.0f,
          { "X.. ... x.. ...",
            "... x.. ... x..",
            "x.x x.x x.x x.x",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ..." },
          { "X.. ..x x.. ..x",
            "... x.. ... x.o",
            "x.x X.x x.x X.x",
            "... ... ... ..x",
            "... ... ... ...",
            "o.. o.. o.. o..",
            "... ... ... ...",
            "... ... ... ..." } },

        { "SWING", 3, 12, 120.0f,
          { "o.. o.. o.. o..",
            "... ... ... ...",
            "x.. x.x x.. x.x",         // ride のかわりに、短い hat を使う
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ..." },
          { "o.. o.. o.. o..",
            "... ..o ... ...",
            "x.. x.x x.. x.x",
            "... ... ... ...",
            "... x.. ... x..",         // claves(スティックの「コッ」)を 2・4 拍に
            "... ... ... ...",
            "... ... ... ...",
            "... ... ... ..." } },

        { "FOXTROT", 4, 16, 108.0f,
          { "X... .... X... ....",
            ".... x... .... x...",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "X... ..x. X... ..x.",
            ".... x... .... x..o",
            "x.x. x.x. x.x. x.xo",
            ".... .... .... ....",
            ".... .... .... ....",
            "o.o. o.o. o.o. o.o.",
            ".... .... .... ....",
            ".... .... .... ...." } },

        { "WALTZ", 4, 12, 118.0f,
          { "X... .... ....",
            ".... x... x...",
            "x.o. x.o. x.o.",
            ".... .... ....",
            ".... .... ....",
            ".... .... ....",
            ".... .... ....",
            ".... .... ...." },
          { "X... .... ..x.",
            ".... x... x..o",
            "xoxo xoxo xoxo",
            ".... .... ....",
            ".... ..x. ....",
            ".... .... ....",
            ".... .... ....",
            ".... .... ...." } },

        { "MARCH", 4, 16, 112.0f,
          { "X... .... X... ....",
            "x.o. X.o. x.o. X.ox",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "X... ..x. X... ..x.",
            "x.xx X.xx x.xx X.xx",
            ".... .... .... ....",
            ".... .... .... ..x.",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            "x... .... x... ...." } },

        // ───────── 下段: LATIN & MORE ─────────
        { "BOSSA NOVA", 4, 16, 84.0f,
          { "X... ..x. x... ..x.",
            ".... .... .... ....",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ....",
            "x..x ..x. ..x. x...",     // claves(ボサノバのリム)
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "X... ..x. x... ..x.",
            ".... .... .... ....",
            "x.o. x.o. x.o. x.o.",
            ".... .... .... ....",
            "x..x ..x. ..x. x...",
            "o.o. o.o. o.o. o.o.",
            ".... ..o. .... ..o.",
            ".... .... .... ...." } },

        { "SAMBA", 4, 16, 100.0f,
          { "o... X... o... X...",     // surdo のように 2・4 拍を強く
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            "x.xx .x.x x.xx .x.x",
            "xoxo xoxo xoxo xoxo",
            "x.xx ..x. x.xx ..x.",
            ".... .... .... ...." },
          { "o... X... o... X...",
            ".... .... .... ....",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ....",
            "x.xx .x.x x.xx .x.x",
            "xoxo xoxo xoxo xoxo",
            "x.xx ..x. x.xx ..x.",
            "x.x. ..x. x.x. ..x." } },

        { "MAMBO", 4, 16, 108.0f,
          { "X... .... X... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ....",
            "x..x ..x. ..x. x...",     // son clave(3-2)
            ".... .... .... ....",
            "..xo x.x. ..xo x.x.",     // 低い tumbao ふうの 2 拍目・4 拍目
            "x... x... x... x..." },   // cowbell は 4 分音符
          { "X... ..x. X... ..x.",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ..x.",
            "x..x ..x. ..x. x...",
            "o.o. o.o. o.o. o.o.",
            "..xo x.x. ..xo x.x.",
            "x.x. x.x. x.x. x.x." } },

        { "CHA CHA", 4, 16, 112.0f,
          { "X... .... X... ....",
            ".... x... .... x...",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ....",
            ".... .... ..x. x.x.",     // 「チャ・チャ・チャ」
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "X... ..x. X... ....",
            ".... x... .... x...",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ....",
            ".... .... ..x. x.x.",
            "o.o. o.o. o.o. o.o.",
            ".... ..x. .... ....",
            "x... .... x... ...." } },

        { "BEGUINE", 4, 16, 100.0f,
          { "X... .... x... ..x.",
            ".... x... .... x...",
            ".... .... .... ....",
            ".... .... .... ....",
            "x.x. x.x. x.x. x.x.",
            ".... .... .... ....",
            "..x. ..x. ..x. ..x.",
            ".... .... .... ...." },
          { "X... ..x. x... ..x.",
            ".... x... .... x..o",
            "x.o. x.o. x.o. x.o.",
            ".... .... .... ....",
            "x.x. x.x. x.x. x.x.",
            "o.o. o.o. o.o. o.o.",
            "..x. ..x. ..xo ..x.",
            ".... .... .... ...." } },

        { "TANGO", 4, 16, 96.0f,
          { "X... x... X... x...",
            ".... X... .... X...",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... ..x. .... ..x.",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "X... x... X... x...",
            "...o X..o ...o X..x",
            ".... .... .... ....",
            ".... .... .... ....",
            "x.x. ..x. x.x. ..x.",
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." } },

        { "REGGAE", 4, 16, 76.0f,
          { ".... .... X... ....",     // one drop: 3 拍目だけにキック
            ".... .... .... ....",
            "x.o. x.o. x.o. x.o.",
            ".... .... .... ....",
            ".... .... X... ....",     // 同じ位置にクラベス(リムショットのかわり)
            ".... .... .... ....",
            ".... .... .... ....",
            ".... .... .... ...." },
          { "x... x... x... x...",     // steppers
            ".... .... .... ....",
            "x.xx x.xx x.xx x.xx",
            ".... .... .... ....",
            ".... .... X... ....",
            "o.o. o.o. o.o. o.o.",
            ".... .... .... ....",
            ".... .... .... ...." } },

        { "BALLAD", 2, 8, 68.0f,
          { "X....x..",
            "........",
            "x.x.x.x.",
            "........",
            "..x...x.",                // claves(サイドスティック)を 2・4 拍に
            "........",
            "........",
            "........" },
          { "X..x.x..",
            "....x...",
            "x.x.x.x.",
            "......x.",
            "..x...x.",
            "o.o.o.o.",
            "........",
            "........" } },
    };
    return rhythms[index < 0 ? 0 : (index >= kNumRhythms ? kNumRhythms - 1 : index)];
}

// 文字の並びを、ステップの強さ(0〜3)の表にする。variation: 0 = A, 1 = B
inline Pattern toPattern (const Rhythm& rhythm, int variation)
{
    Pattern pattern {};
    const char* const* rows = variation > 0 ? rhythm.b : rhythm.a;
    for (int t = 0; t < kNumTracks; ++t)
    {
        int step = 0;
        for (const char* c = rows[t]; *c != 0 && step < kNumSteps; ++c)
        {
            std::uint8_t v = 0;
            bool isStep = true;
            switch (*c)
            {
                case '.': v = 0; break;
                case 'o': v = 1; break;
                case 'x': v = 2; break;
                case 'X': v = 3; break;
                default: isStep = false; break;   // 空白などは読み飛ばす
            }
            if (isStep) pattern[static_cast<size_t> (t)][static_cast<size_t> (step++)] = v;
        }
    }
    return pattern;
}

// 書いてある文字の数(空白を除く)。長さと合っているかのテスト用
inline int countSteps (const char* row)
{
    int n = 0;
    for (const char* c = row; *c != 0; ++c) if (*c != ' ') ++n;
    return n;
}

// ───────────── キット(音色セット) ─────────────
struct Kit
{
    const char* name;
    int category;          // kKitCategoryNames の番号
    float tune;            // 全楽器の音程のずらし(-0.2〜+0.2)
    float decay;           // 全楽器の長さの倍率
    float warm, wobble, rot, cheap, hiss;
    float muffle;          // Hz
    float echo, reverb;
};

inline constexpr const char* kKitCategoryNames[] = { "warm", "dusty", "toy", "room" };
inline constexpr int kNumKitCategories = 4;
enum { kWarm = 0, kDusty = 1, kToy = 2, kRoom = 3 };

inline constexpr int kNumKits = 12;

inline const Kit& getKit (int index)
{
    static const Kit kits[kNumKits] =
    {
        //  name                 category  tune   decay  warm   wobble rot    cheap  hiss   muffle   echo   reverb
        // ── warm ──
        { "soft wood",         kWarm, 0.00f, 1.00f, 0.73f, 0.15f, 0.05f, 0.02f, 0.01f, 7225.0f, 0.04f, 0.05f },
        { "cardboard box",     kWarm, -0.05f, 0.85f, 0.78f, 0.20f, 0.10f, 0.10f, 0.03f, 5525.0f, 0.03f, 0.04f },
        { "kitchen floor",     kWarm, 0.05f, 0.90f, 0.58f, 0.12f, 0.05f, 0.05f, 0.02f, 7225.0f, 0.05f, 0.08f },
        { "sunday afternoon",  kWarm, 0.00f, 1.10f, 0.83f, 0.25f, 0.08f, 0.04f, 0.02f, 6375.0f, 0.06f, 0.09f },
        // ── dusty ──
        { "old cassette",      kDusty, -0.03f, 1.00f, 0.68f, 0.40f, 0.30f, 0.15f, 0.05f, 4250.0f, 0.05f, 0.05f },
        { "basement tape",     kDusty, -0.08f, 1.10f, 0.78f, 0.50f, 0.40f, 0.20f, 0.06f, 3230.0f, 0.07f, 0.07f },
        { "dust cover",        kDusty, 0.00f, 0.90f, 0.63f, 0.30f, 0.25f, 0.10f, 0.04f, 5525.0f, 0.04f, 0.03f },
        // ── toy ──
        { "toy organ box",     kToy, 0.15f, 0.70f, 0.48f, 0.15f, 0.05f, 0.35f, 0.02f, 8075.0f, 0.03f, 0.03f },
        { "pocket keyboard",   kToy, 0.20f, 0.60f, 0.43f, 0.10f, 0.05f, 0.50f, 0.02f, 8075.0f, 0.02f, 0.03f },
        // ── room ──
        { "tiled bath",        kRoom, 0.00f, 1.00f, 0.58f, 0.15f, 0.05f, 0.03f, 0.02f, 7225.0f, 0.10f, 0.17f },
        { "empty hall",        kRoom, -0.02f, 1.10f, 0.63f, 0.20f, 0.10f, 0.04f, 0.02f, 6800.0f, 0.07f, 0.20f },
        { "paper lantern",     kRoom, 0.02f, 0.95f, 0.68f, 0.30f, 0.12f, 0.06f, 0.03f, 5950.0f, 0.12f, 0.14f },
    };
    return kits[index < 0 ? 0 : (index >= kNumKits ? kNumKits - 1 : index)];
}

// キットから、音色の項目(先頭 kNumKitParams 個)を作る。演奏用の項目は初期値のまま
inline Params getKitParams (int index)
{
    const auto& k = getKit (index);
    Params p;
    const auto tune = [&k] (float base) { const float v = base + k.tune; return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };
    const auto decay = [&k] (float base) { const float v = base * k.decay; return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };

    p.kickTune    = tune (0.45f);  p.kickDecay    = decay (0.45f);
    p.snareTune   = tune (0.45f);  p.snareDecay   = decay (0.40f);
    p.hatTune     = tune (0.50f);  p.hatDecay     = decay (0.35f);
    p.cymbalTune  = tune (0.50f);  p.cymbalDecay  = decay (0.45f);
    p.clavesTune  = tune (0.50f);  p.clavesDecay  = decay (0.35f);
    p.maracasTune = tune (0.50f);  p.maracasDecay = decay (0.40f);
    p.congaTune   = tune (0.45f);  p.congaDecay   = decay (0.45f);
    p.bellTune    = tune (0.50f);  p.bellDecay    = decay (0.40f);

    p.warm = k.warm; p.wobble = k.wobble; p.rot = k.rot; p.cheap = k.cheap; p.hiss = k.hiss;
    p.muffle = k.muffle; p.dlyMix = k.echo; p.revMix = k.reverb;
    return p;
}

} // namespace hdm
