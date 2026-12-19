// つまみ(パラメーター)の一覧。音の部分と画面の両方がここを参照します。
// 一覧(X-macro)に1行足すと、画面の部品・DAW のつまみ・保存・MIDI LEARN の対象に自動で反映されます。
#pragma once
#include <array>
#include <cstdint>

namespace hdm
{

// X(変数名, 画面の表示名, 日本語メモ(画面には出ません), 最小, 最大, 初期値, つまみ中央の値, 単位)
//   「中央の値」が 0 のものは均等な目盛りになります。
//   表示名にスペースがある場合、つまみの下には「最初のスペースより後ろ」だけを出します。
#define HDM_PARAMS(X) \
    X(kickLevel,   "KICK LEVEL",    "キック音量",       0.0f,    1.0f,    0.85f,  0.0f,    "")    \
    X(kickTune,    "KICK TUNE",     "キック音程",       0.0f,    1.0f,    0.45f,  0.0f,    "")    \
    X(kickDecay,   "KICK DECAY",    "キック長さ",       0.0f,    1.0f,    0.45f,  0.0f,    "")    \
    X(snareLevel,  "SNARE LEVEL",   "スネア音量",       0.0f,    1.0f,    0.70f,  0.0f,    "")    \
    X(snareTune,   "SNARE TUNE",    "スネア音程",       0.0f,    1.0f,    0.45f,  0.0f,    "")    \
    X(snareDecay,  "SNARE DECAY",   "スネア長さ",       0.0f,    1.0f,    0.40f,  0.0f,    "")    \
    X(hatLevel,    "HAT LEVEL",     "ハット音量",       0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(hatTune,     "HAT TUNE",      "ハット音程",       0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(hatDecay,    "HAT DECAY",     "ハット長さ",       0.0f,    1.0f,    0.35f,  0.0f,    "")    \
    X(cymbalLevel, "CYMBAL LEVEL",  "シンバル音量",     0.0f,    1.0f,    0.40f,  0.0f,    "")    \
    X(cymbalTune,  "CYMBAL TUNE",   "シンバル音程",     0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(cymbalDecay, "CYMBAL DECAY",  "シンバル長さ",     0.0f,    1.0f,    0.45f,  0.0f,    "")    \
    X(clavesLevel, "CLAVES LEVEL",  "クラベス音量",     0.0f,    1.0f,    0.55f,  0.0f,    "")    \
    X(clavesTune,  "CLAVES TUNE",   "クラベス音程",     0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(clavesDecay, "CLAVES DECAY",  "クラベス長さ",     0.0f,    1.0f,    0.35f,  0.0f,    "")    \
    X(maracasLevel,"MARACAS LEVEL", "マラカス音量",     0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(maracasTune, "MARACAS TUNE",  "マラカス音程",     0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(maracasDecay,"MARACAS DECAY", "マラカス長さ",     0.0f,    1.0f,    0.40f,  0.0f,    "")    \
    X(congaLevel,  "CONGA LEVEL",   "コンガ音量",       0.0f,    1.0f,    0.60f,  0.0f,    "")    \
    X(congaTune,   "CONGA TUNE",    "コンガ音程",       0.0f,    1.0f,    0.45f,  0.0f,    "")    \
    X(congaDecay,  "CONGA DECAY",   "コンガ長さ",       0.0f,    1.0f,    0.45f,  0.0f,    "")    \
    X(bellLevel,   "BELL LEVEL",    "カウベル音量",     0.0f,    1.0f,    0.40f,  0.0f,    "")    \
    X(bellTune,    "BELL TUNE",     "カウベル音程",     0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(bellDecay,   "BELL DECAY",    "カウベル長さ",     0.0f,    1.0f,    0.40f,  0.0f,    "")    \
    /* ここから下は、音色セット(キット)に含まれる「あたたかさ・劣化・空間」 */               \
    X(warm,        "WARM",          "あたたかさ",       0.0f,    1.0f,    0.72f,  0.0f,    "")    \
    X(wobble,      "WOBBLE",        "テープ揺れ",       0.0f,    1.0f,    0.20f,  0.0f,    "")    \
    X(rot,         "ROT",           "朽ち",             0.0f,    1.0f,    0.10f,  0.0f,    "")    \
    X(cheap,       "CHEAP",         "安っぽさ",         0.0f,    1.0f,    0.08f,  0.0f,    "")    \
    X(hiss,        "HISS",          "砂嵐",             0.0f,    1.0f,    0.02f,  0.0f,    "")    \
    X(muffle,      "MUFFLE",        "こもり",         500.0f, 18000.0f,  7000.0f, 4000.0f,  "Hz")  \
    X(dlyTime,     "TIME",          "こだま間隔",      40.0f, 1000.0f,   375.0f, 300.0f,   "ms")  \
    X(dlyFb,       "REPEAT",        "こだま回数",       0.0f,    0.9f,    0.25f,  0.0f,    "")    \
    X(dlyMix,      "ECHO",          "こだま量",         0.0f,    1.0f,    0.04f,  0.0f,    "")    \
    X(revSize,     "SIZE",          "部屋の広さ",       0.0f,    1.0f,    0.50f,  0.0f,    "")    \
    X(revMix,      "REVERB",        "残響量",           0.0f,    1.0f,    0.05f,  0.0f,    "")    \
    /* ここから下は演奏用の設定。キットを切り替えても変わりません */                         \
    X(swing,       "SWING",         "跳ね",             0.0f,    1.0f,    0.0f,   0.0f,    "")    \
    X(loose,       "LOOSE",         "よれ(人間味)",     0.0f,    1.0f,    0.10f,  0.0f,    "")    \
    X(tempo,       "TEMPO",         "速さ",            40.0f,  240.0f,    96.0f,  0.0f,    "bpm") \
    X(play,        "PLAY",          "再生",             0.0f,    1.0f,    0.0f,   0.0f,    "")    \
    X(seqSound,    "SEQ SOUND",     "内蔵リズムの音",   0.0f,    1.0f,    1.0f,   0.0f,    "")    \
    X(volume,      "VOLUME",        "音量",             0.0f,    1.0f,    0.70f,  0.0f,    "")    \
    X(feel,        "FEEL",          "ノリ(前ノリ〜レイドバック)", 0.0f, 4.0f, 1.0f, 0.0f, "")    \
    X(depth,       "FEEL DEPTH",    "ノリの深さ",       0.0f,    1.0f,    0.75f,  0.0f,    "")    \
    X(rhythm,      "RHYTHM",        "リズムの種類",     0.0f,   15.0f,    0.0f,   0.0f,    "")    \
    X(variation,   "VARIATION",     "バリエーション A/B", 0.0f,  1.0f,    0.0f,   0.0f,    "")

struct Params
{
#define HDM_FIELD(id, label, jp, lo, hi, def, mid, unit) float id = def;
    HDM_PARAMS (HDM_FIELD)
#undef HDM_FIELD
};

struct ParamInfo
{
    const char* id;
    const char* label;
    float min, max, def, mid;
    const char* unit;
    float Params::* field;
};

inline constexpr ParamInfo kParams[] =
{
#define HDM_INFO(id, label, jp, lo, hi, def, mid, unit) { #id, label, lo, hi, def, mid, unit, &Params::id },
    HDM_PARAMS (HDM_INFO)
#undef HDM_INFO
};

inline constexpr int kNumParams = static_cast<int> (sizeof (kParams) / sizeof (kParams[0]));

// 先頭からこの数までが「音色セット(キット)」。残りは演奏用の設定
inline constexpr int kNumKitParams = 35;
inline constexpr int kNumPerformanceParams = 10;
static_assert (kNumParams == kNumKitParams + kNumPerformanceParams, "parameter list changed: update kNumKitParams");

// id(文字)から番号を調べる
inline int paramIndexOf (const char* id)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const char* a = kParams[i].id; const char* b = id;
        while (*a != 0 && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0) return i;
    }
    return 0;
}

// ── トラック(楽器) ──
inline constexpr int kNumTracks = 8;
inline constexpr int kNumSteps  = 16;
inline constexpr const char* kTrackNames[kNumTracks] = { "kick", "snare", "hat", "cymbal", "claves", "maracas", "conga", "bell" };

enum Track { kKick = 0, kSnare = 1, kHat = 2, kCymbal = 3, kClaves = 4, kMaracas = 5, kConga = 6, kBell = 7 };

// ステップの強さ: 0=なし 1=弱(ゴースト) 2=ふつう 3=アクセント
inline constexpr float kStepVelocity[4] = { 0.0f, 0.68f, 0.84f, 1.0f };

using Pattern = std::array<std::array<std::uint8_t, kNumSteps>, kNumTracks>;

// ── ノリ(FEEL) ──
// 楽器ごとの「拍からのずれ」を、1拍(4分音符)の何分の何かで表します。マイナスは前(突っ込む)、プラスは後ろ(もたる)。
// 後ノリ・レイドバックでは、スネアなどの裏拍がいちばん遅れ、キックは拍の頭に残ります。値は DEPTH つまみ(1.0 でこの値)で増減します。
//   並びは kTrackNames と同じ: kick, snare, hat, cymbal, claves, maracas, conga, bell
inline constexpr int kNumFeels = 5;
inline constexpr const char* kFeelNames[kNumFeels] = { "AHEAD", "JUST", "BEHIND", "LAID BACK", "DRAG" };
inline constexpr float kFeelOffsets[kNumFeels][kNumTracks] =
{
    { -0.012f, -0.022f, -0.030f, -0.030f, -0.020f, -0.028f, -0.022f, -0.025f },   // AHEAD   前ノリ(少し突っ込む)
    {  0.000f,  0.000f,  0.000f,  0.000f,  0.000f,  0.000f,  0.000f,  0.000f },   // JUST    ジャスト
    {  0.010f,  0.035f,  0.022f,  0.022f,  0.030f,  0.026f,  0.026f,  0.022f },   // BEHIND  後ノリ
    {  0.000f,  0.075f,  0.045f,  0.045f,  0.060f,  0.050f,  0.055f,  0.050f },   // LAID BACK レイドバック(スネアが大きく遅れる)
    {  0.015f,  0.120f,  0.075f,  0.075f,  0.100f,  0.085f,  0.090f,  0.080f },   // DRAG    ずるずる(よれよれに遅れる)
};
// いちばん前にずれる量(拍)。内蔵リズムはこの分だけ先に読んで、前ノリの音を間に合わせる
inline constexpr float kMaxEarlyBeats = 0.040f;

inline float feelOffsetBeats (int feel, int track, float depth)
{
    const int f = feel < 0 ? 0 : (feel >= kNumFeels ? kNumFeels - 1 : feel);
    const int t = track < 0 ? 0 : (track >= kNumTracks ? kNumTracks - 1 : track);
    return kFeelOffsets[f][t] * depth;
}

} // namespace hdm
