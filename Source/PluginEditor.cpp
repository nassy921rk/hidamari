#include "PluginEditor.h"

namespace
{
constexpr int kWidth = 900, kHeight = 680;

// 木の箱 + 金属のパネル + 黒いつまみ + 暗い表示窓。
// 色を変えたいときは、ここだけ直します。
namespace colour
{
    // 木の箱(外側の枠と、内側のパネル)
    const juce::Colour woodLight  { 0xff9c6a3e };   // 木の明るい筋
    const juce::Colour woodDark   { 0xff5b3920 };   // 木の暗い筋
    const juce::Colour panelShade { 0xff24140a };   // パネルを暗くする色(濃いほど暗いパネル)
    const juce::Colour bodyEdge   { 0xff141210 };   // 本体のいちばん外側
    const juce::Colour bodyTop    { 0xff403b35 };   // 本体(上)
    const juce::Colour bodyBottom { 0xff2c2825 };   // 本体(下)
    const juce::Colour ink        { 0xffe6dcc6 };   // 本体の上の文字・線(生成り)
    const juce::Colour soft       { 0xffcdbf9f };   // 小さな文字
    const juce::Colour groove     { 0xff1c1a18 };   // つまみの溝・区切り線
    const juce::Colour sun        { 0xffeaa94a };   // ロゴの日だまり
    // 液晶風の窓(淡い黄緑がかった灰色 + 濃い緑茶の文字)
    const juce::Colour lcd        { 0xffbfc29a };
    const juce::Colour lcdText    { 0xff2f3322 };
    const juce::Colour lcdLine    { 0xff9ea27a };
    const juce::Colour lcdFrame   { 0xff191715 };
    // キー(生成りの樹脂)
    const juce::Colour keyFace    { 0xffe9e1cc };
    const juce::Colour keyPressed { 0xffcfc6ae };
    const juce::Colour keyEdge    { 0xff17140f };
    const juce::Colour keyShadow  { 0xff0e0d0b };
    const juce::Colour keyInk     { 0xff2a2620 };   // キーの文字
    const juce::Colour lampOn     { 0xffff9a3c };
    const juce::Colour lampOff    { 0xff6b5f4d };
    // つまみ(生成りのアルミ風)
    const juce::Colour knobTop    { 0xfff1ead8 };
    const juce::Colour knobBottom { 0xffb5ab93 };
    const juce::Colour knobRidge  { 0xff857b67 };
    const juce::Colour pointer    { 0xff2a2620 };
    const juce::Colour tomato     { 0xffd9573b };
    const juce::Colour amber      { 0xffe8a23a };
    const juce::Colour olive      { 0xff9cbc5a };
    const juce::Colour hint       { 0xff7fc0b6 };   // CC 番号などの補足
    const juce::Colour arcFeel    { 0xffe0a24a };   // FEEL まわりのつまみの弧
    const juce::Colour arcMain    { 0xffe0775a };   // TEMPO / VOLUME
    const juce::Colour arcSound   { 0xffd2a45e };   // SOUND
    const juce::Colour arcSpace   { 0xff6fb3ab };   // SPACE
}

// 楽器ごとの色(つまみの弧・パッド・リズムの窓で共通)
const juce::Colour trackColours[hdm::kNumTracks] =
{
    juce::Colour (0xffd9573b),   // kick     tomato
    juce::Colour (0xffe8a23a),   // snare    amber
    juce::Colour (0xff4fa095),   // hat      teal
    juce::Colour (0xff6aa0cf),   // cymbal   sky
    juce::Colour (0xffd98aa0),   // claves   rose
    juce::Colour (0xff9cbc5a),   // maracas  olive
    juce::Colour (0xff9a82c8),   // conga    violet
    juce::Colour (0xffa4825a),   // bell     sand brown
};

juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

int paramIndex (const char* id)
{
    for (int i = 0; i < hdm::kNumParams; ++i)
        if (juce::String (hdm::kParams[i].id) == id) return i;
    jassertfalse;
    return 0;
}

// Windows では Segoe UI、なければ標準のゴシック
juce::String sansName()
{
    static const juce::String name = [] ()
    {
        const auto names = juce::Font::findAllTypefaceNames();
        for (auto* candidate : { "Segoe UI", "Helvetica Neue", "Arial" })
            if (names.contains (candidate)) return juce::String (candidate);
        return juce::Font::getDefaultSansSerifFontName();
    }();
    return name;
}

juce::String monoName()
{
    static const juce::String name = [] ()
    {
        const auto names = juce::Font::findAllTypefaceNames();
        for (auto* candidate : { "Consolas", "Menlo", "Courier New" })
            if (names.contains (candidate)) return juce::String (candidate);
        return juce::Font::getDefaultMonospacedFontName();
    }();
    return name;
}

juce::Font font (float height, int style = juce::Font::plain) { return juce::Font (juce::FontOptions (sansName(), height, style)); }
juce::Font mono (float height) { return juce::Font (juce::FontOptions (monoName(), height, juce::Font::plain)); }

// つまみの名前から、画面に出す短い名前を作る("KICK TUNE" → "TUNE")
juce::String shortLabel (const char* label)
{
    const juce::String text (label);
    return text.containsChar (' ') ? text.fromFirstOccurrenceOf (" ", false, false) : text;
}

// ───────── 寸法(キャンバスの座標) ─────────
const juce::Rectangle<float> kPanel { 14.0f, 14.0f, 872.0f, 652.0f };

constexpr int kRhythmX = 50, kRhythmY = 576, kRhythmW = 92, kRhythmH = 30, kRhythmGap = 8;   // リズムのキー(下に2段)
constexpr int kFeelKeyX = 50, kFeelKeyY = 162, kFeelKeyW = 82, kFeelKeyH = 24, kFeelKeyPitch = 86;  // ノリのキー(横一列)
const juce::Rectangle<int> kMonitorArea { 50, 196, 420, 74 };
const juce::Rectangle<int> kDisplayArea { 268, 44, 262, 70 };
constexpr int kStripX = 46, kStripW = 76, kStripY = 296;

// 液晶風の窓
void drawDisplayWindow (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (area.translated (0.0f, 1.0f).expanded (1.5f), 4.5f);
    g.setColour (colour::lcdFrame);
    g.fillRoundedRectangle (area.expanded (1.5f), 4.0f);
    g.setGradientFill (juce::ColourGradient (colour::lcd.brighter (0.06f), 0.0f, area.getY(), colour::lcd.darker (0.06f), 0.0f, area.getBottom(), false));
    g.fillRoundedRectangle (area, 2.5f);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawRoundedRectangle (area.reduced (0.5f), 2.5f, 1.0f);
}

// ───────── 木目と金属のパネル ─────────
float hash01 (int x, int seed)
{
    unsigned h = static_cast<unsigned> (x) * 374761393u + static_cast<unsigned> (seed) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float> (h & 0xffffffu) / 16777216.0f;
}

float valueNoise (float x, int seed)
{
    const int i = static_cast<int> (std::floor (x));
    const float f = x - static_cast<float> (i);
    const float u = f * f * (3.0f - 2.0f * f);
    return hash01 (i, seed) + (hash01 (i + 1, seed) - hash01 (i, seed)) * u;
}

juce::Image makeBackground()
{
    juce::Image image (juce::Image::ARGB, kWidth, kHeight, true);
    {
        // 木目: 横に長い筋(y ごとの濃さ)に、ゆるい濃淡と細かい孔を重ねる
        juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < kHeight; ++y)
        {
            const float fy = static_cast<float> (y);
            const float band = 0.5f * valueNoise (fy * 0.045f, 1) + 0.3f * valueNoise (fy * 0.21f, 2) + 0.2f * valueNoise (fy * 1.3f, 3);
            const float ring = 0.5f + 0.5f * std::sin (fy * 0.11f + valueNoise (fy * 0.02f, 7) * 6.0f);
            for (int x = 0; x < kWidth; ++x)
            {
                const float fx = static_cast<float> (x);
                const float streak = valueNoise (fx * 0.010f + hash01 (y, 9) * 40.0f, 5);
                const float pore = hash01 (x * 7919 + y * 104729, 11) - 0.5f;
                const float t = juce::jlimit (0.0f, 1.0f, 0.46f * band + 0.26f * ring + 0.22f * streak + 0.06f * pore + 0.04f);
                data.setPixelColour (x, y, colour::woodDark.interpolatedWith (colour::woodLight, t));
            }
        }
    }

    juce::Graphics g (image);

    // 箱のふちの丸み(外側ほど暗い)
    const auto edge = [&g] (float x1, float y1, float x2, float y2, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.40f), x1, y1, juce::Colours::transparentBlack, x2, y2, false));
        g.fillRect (r);
    };
    edge (0, 0, 14, 0, { 0, 0, 14, static_cast<float> (kHeight) });
    edge (static_cast<float> (kWidth), 0, kWidth - 14.0f, 0, { kWidth - 14.0f, 0, 14, static_cast<float> (kHeight) });
    edge (0, 0, 0, 12, { 0, 0, static_cast<float> (kWidth), 12 });
    edge (0, static_cast<float> (kHeight), 0, kHeight - 12.0f, { 0, kHeight - 12.0f, static_cast<float> (kWidth), 12 });

    // 内側のパネル: 同じ木を、一段暗くはめ込む(影 → 暗い木 → 縁の光)
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (kPanel.translated (0.0f, 2.5f).expanded (2.0f), 12.0f);
    g.setColour (colour::panelShade.withAlpha (0.30f));
    g.fillRoundedRectangle (kPanel, 10.0f);
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (kPanel, 10.0f);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), 0.0f, kPanel.getY(), juce::Colours::transparentWhite, 0.0f, kPanel.getY() + 110.0f, false));
        g.fillRect (kPanel);
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, kPanel.getBottom() - 80.0f, juce::Colours::black.withAlpha (0.18f), 0.0f, kPanel.getBottom(), false));
        g.fillRect (kPanel);
    }
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawRoundedRectangle (kPanel.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (kPanel.expanded (0.5f), 10.5f, 1.0f);

    // ロゴのそばの「日だまり」: やわらかい光の円
    {
        const juce::Point<float> c (66.0f, 72.0f);
        g.setGradientFill (juce::ColourGradient (colour::sun.withAlpha (0.35f), c.x, c.y, juce::Colours::transparentBlack, c.x + 34.0f, c.y, true));
        g.fillEllipse (c.x - 34.0f, c.y - 34.0f, 68.0f, 68.0f);
        g.setGradientFill (juce::ColourGradient (colour::sun.brighter (0.25f), c.x - 6.0f, c.y - 8.0f, colour::sun.darker (0.2f), c.x + 10.0f, c.y + 12.0f, false));
        g.fillEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f);
    }

    // 区切りの細い線(ヘッダーの下)
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (50.0f, 133.0f, 800.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (50.0f, 134.0f, 800.0f, 1.0f);
    return image;
}
} // namespace

// ───────────── 見た目 ─────────────
BoxLook::BoxLook()
{
    setColour (juce::ComboBox::backgroundColourId, colour::lcd);
    setColour (juce::ComboBox::textColourId, colour::lcdText);
    setColour (juce::ComboBox::outlineColourId, colour::lcdFrame);
    setColour (juce::ComboBox::arrowColourId, colour::lcdText);
    setColour (juce::PopupMenu::backgroundColourId, colour::lcd);
    setColour (juce::PopupMenu::textColourId, colour::lcdText);
    setColour (juce::PopupMenu::headerTextColourId, colour::lcdText.withAlpha (0.6f));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::lcdText);
    setColour (juce::PopupMenu::highlightedTextColourId, colour::lcd);
    setColour (juce::TextButton::buttonColourId, colour::keyFace);
    setColour (juce::TextButton::buttonOnColourId, colour::lampOn);
    setColour (juce::TextButton::textColourOffId, colour::keyInk);
    setColour (juce::TextButton::textColourOnId, colour::keyInk);
    setColour (juce::BubbleComponent::backgroundColourId, colour::lcd);
    setColour (juce::BubbleComponent::outlineColourId, colour::lcdFrame);
    setColour (juce::TooltipWindow::textColourId, colour::lcdText);
}

// 一覧は別ウィンドウにせず、プラグイン画面の中に開く(DAW との相性対策)
juce::PopupMenu::Options BoxLook::getOptionsForComboBoxPopupMenu (juce::ComboBox& box, juce::Label& label)
{
    juce::ignoreUnused (label);
    return juce::PopupMenu::Options()
        .withTargetComponent (&box)
        .withParentComponent (box.getParentComponent())
        .withMinimumNumColumns (box.getNumItems() > 8 ? 4 : 1)
        .withMaximumNumColumns (box.getNumItems() > 8 ? 4 : 1)
        .withStandardItemHeight (28);
}

juce::Font BoxLook::getComboBoxFont (juce::ComboBox& box) { return mono (box.getWidth() < 100 ? 12.5f : 14.0f); }
juce::Font BoxLook::getPopupMenuFont() { return font (14.0f); }
juce::Font BoxLook::getTextButtonFont (juce::TextButton&, int) { return font (10.5f, juce::Font::bold).withExtraKerningFactor (0.06f); }

void BoxLook::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&)
{
    const auto area = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));
    drawDisplayWindow (g, area.reduced (0.0f, 0.5f));

    juce::Path arrow;
    const float cx = static_cast<float> (width) - 14.0f, cy = static_cast<float> (height) * 0.5f;
    arrow.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
    g.setColour (colour::lcdText);
    g.fillPath (arrow);
}

void BoxLook::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool highlighted, bool down)
{
    const auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool pressed = down || button.getToggleState();
    g.setColour (colour::keyShadow);
    g.fillRoundedRectangle (r.translated (0.0f, pressed ? 0.5f : 1.5f), 3.0f);
    const auto face = r.withTrimmedBottom (pressed ? 0.5f : 1.5f).translated (0.0f, pressed ? 1.0f : 0.0f);
    const auto base = pressed ? colour::keyPressed : colour::keyFace.brighter (highlighted ? 0.05f : 0.0f);
    g.setGradientFill (juce::ColourGradient (base, 0.0f, face.getY(), base.darker (0.08f), 0.0f, face.getBottom(), false));
    g.fillRoundedRectangle (face, 3.0f);
    g.setColour (colour::keyEdge);
    g.drawRoundedRectangle (face, 3.0f, 1.0f);
}

// 生成りのアルミ風つまみ。ふちに細かい溝、まわりに値を示す色の弧
void BoxLook::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (juce::jmin (5.0f, static_cast<float> (width) * 0.12f));
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + position * (endAngle - startAngle);
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const bool small = radius < 22.0f;

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);

    g.setColour (colour::groove);
    g.strokePath (track, juce::PathStrokeType (small ? 2.2f : 2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (small ? 2.4f : 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 目盛りの点(11個)
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * static_cast<float> (i) / 10.0f;
        const auto p = centre.getPointOnCircumference (radius + 2.2f, a);
        g.setColour (colour::soft.withAlpha (i == 0 || i == 5 || i == 10 ? 0.9f : 0.4f));
        g.fillEllipse (p.x - 0.9f, p.y - 0.9f, 1.8f, 1.8f);
    }

    const float cap = radius - (small ? 4.5f : 7.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (centre.x - cap - 1.0f, centre.y - cap + 2.0f, cap * 2.0f + 2.0f, cap * 2.0f + 2.0f);

    // ふちの溝(つまみをつまむ所)
    g.setColour (colour::knobRidge);
    g.fillEllipse (centre.x - cap, centre.y - cap, cap * 2.0f, cap * 2.0f);
    const int ridges = small ? 24 : 36;
    for (int i = 0; i < ridges; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * static_cast<float> (i) / static_cast<float> (ridges);
        g.setColour (colour::knobTop.withAlpha (0.55f));
        g.drawLine ({ centre.getPointOnCircumference (cap - 0.2f, a), centre.getPointOnCircumference (cap - (small ? 2.2f : 3.0f), a) }, 1.0f);
    }
    // 上面の皿
    const float face = cap - (small ? 2.6f : 3.6f);
    g.setGradientFill (juce::ColourGradient (colour::knobTop, centre.x - face * 0.6f, centre.y - face, colour::knobBottom, centre.x + face * 0.6f, centre.y + face, false));
    g.fillEllipse (centre.x - face, centre.y - face, face * 2.0f, face * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.drawEllipse (centre.x - face + 0.5f, centre.y - face + 0.5f, face * 2.0f - 1.0f, face * 2.0f - 1.0f, 1.0f);

    g.setColour (colour::pointer);
    g.drawLine ({ centre.getPointOnCircumference (face * 0.18f, angle), centre.getPointOnCircumference (face * 0.88f, angle) }, small ? 2.2f : 2.8f);
}

// 縦のスライダー(金属のつまみを上下に動かす)
void BoxLook::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    // 上端・下端(つまみの中心が動く範囲)。単一値のスライダーでは min/max の位置が渡されないので、自分で計算する
    juce::ignoreUnused (minSliderPos, maxSliderPos);
    const float thumb = static_cast<float> (getSliderThumbRadius (slider));
    const float top = static_cast<float> (y) + thumb, bottom = static_cast<float> (y + height) - thumb;
    const auto accent = slider.findColour (juce::Slider::trackColourId);

    // 目盛り(左右に 11 本)
    for (int i = 0; i <= 10; ++i)
    {
        const float ty = bottom + (top - bottom) * static_cast<float> (i) / 10.0f;
        const float len = (i == 0 || i == 5 || i == 10) ? 6.5f : 4.0f;
        g.setColour (colour::soft.withAlpha (i == 0 || i == 5 || i == 10 ? 0.85f : 0.45f));
        g.fillRect (cx - 15.0f - len + 3.0f, ty - 0.5f, len, 1.0f);
        g.fillRect (cx + 15.0f - 3.0f, ty - 0.5f, len, 1.0f);
    }

    // みぞ
    const auto slot = juce::Rectangle<float> (cx - 2.5f, top - 6.0f, 5.0f, bottom - top + 12.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (slot.translated (0.0f, 1.0f).expanded (0.5f, 0.0f), 2.5f);
    g.setColour (colour::groove);
    g.fillRoundedRectangle (slot, 2.5f);
    g.setColour (accent);
    g.fillRoundedRectangle (cx - 1.0f, sliderPos, 2.0f, bottom + 5.0f - sliderPos, 1.0f);

    // つまみ(生成りの小さな箱)
    const auto cap = juce::Rectangle<float> (cx - 13.0f, sliderPos - 7.5f, 26.0f, 15.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 2.5f);
    g.setGradientFill (juce::ColourGradient (colour::knobTop, 0.0f, cap.getY(), colour::knobBottom, 0.0f, cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.5f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawRoundedRectangle (cap.reduced (0.5f), 2.5f, 1.0f);
    g.setColour (colour::pointer);
    g.fillRect (cap.getX() + 3.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 6.0f, 2.0f);
}

// プラスチックのキー
void KeyButton::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const bool on = getToggleState();
    const bool pressed = on || isButtonDown;
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float lift = pressed ? 1.0f : (getHeight() < 24 ? 1.8f : 3.0f);

    g.setColour (colour::keyShadow);
    g.fillRoundedRectangle (r.withTrimmedTop (1.5f), 3.0f);

    const auto face = juce::Rectangle<float> (r.getX(), r.getY() + (pressed ? 1.5f : 0.0f), r.getWidth(), r.getHeight() - lift - (pressed ? 0.5f : 0.0f));
    auto top = pressed ? colour::keyPressed : colour::keyFace.brighter (isMouseOver ? 0.04f : 0.0f);
    auto bottom = pressed ? colour::keyPressed.darker (0.07f) : colour::keyFace.darker (0.08f);
    if (accent.isOpaque() && flash > 0.01f)
    {
        top = top.interpolatedWith (accent, flash * 0.85f);
        bottom = bottom.interpolatedWith (accent, flash * 0.85f);
    }
    g.setGradientFill (juce::ColourGradient (top, 0.0f, face.getY(), bottom, 0.0f, face.getBottom(), false));
    g.fillRoundedRectangle (face, 3.0f);
    g.setColour (colour::keyEdge);
    g.drawRoundedRectangle (face, 3.0f, 1.0f);
    if (! pressed)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillRect (face.getX() + 3.0f, face.getY() + 1.0f, face.getWidth() - 6.0f, 1.0f);
    }

    float textLeft = face.getX() + 3.0f;
    if (lamp)
    {
        const float cx = face.getX() + 9.0f, cy = face.getCentreY();
        if (on)
        {
            g.setColour (colour::lampOn.withAlpha (0.28f));
            g.fillEllipse (cx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
            g.setColour (colour::lampOn);
        }
        else g.setColour (colour::lampOff);
        g.fillEllipse (cx - 3.2f, cy - 3.2f, 6.4f, 6.4f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (cx - 3.2f, cy - 3.2f, 6.4f, 6.4f, 0.8f);
        textLeft += 11.0f;
    }
    else if (accent.isOpaque())
    {
        g.setColour (accent);
        g.fillRoundedRectangle (face.getX() + 6.0f, face.getY() + 3.0f, face.getWidth() - 12.0f, 2.5f, 1.2f);
    }

    g.setColour (on && ! lamp ? colour::tomato.darker (0.25f) : colour::keyInk);
    g.setFont (font (fontSize, juce::Font::bold).withExtraKerningFactor (0.05f));
    g.drawText (text, juce::Rectangle<float> (textLeft, face.getY() + (accent.isOpaque() && ! lamp ? 3.0f : 0.0f), face.getRight() - textLeft - 2.0f, face.getHeight() - (accent.isOpaque() && ! lamp ? 3.0f : 0.0f)),
                juce::Justification::centred, false);
}

// ───────────── 画面 ─────────────
HidamariEditor::HidamariEditor (HidamariProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);
    background = makeBackground();

    // ── リズムのキー ──
    for (int i = 0; i < hdm::kNumRhythms; ++i)
    {
        const juce::String name (hdm::getRhythm (i).name);
        const int col = i % 8, row = i / 8;
        makeKey (rhythmKeys[static_cast<size_t> (i)], { kRhythmX + col * (kRhythmW + kRhythmGap), kRhythmY + row * (kRhythmH + 8), kRhythmW, kRhythmH },
                 name, -1, name.length() > 7 ? 8.2f : 10.5f);
        rhythmKeys[static_cast<size_t> (i)].onClick = [this, i] { processor.loadRhythm (i); };
    }
    targets.push_back ({ paramIndex ("rhythm"), { kRhythmX - 4, kRhythmY - 3, 8 * kRhythmW + 7 * kRhythmGap + 8, 2 * kRhythmH + 14 } });

    // ── A / B、PLAY、SEQ ──
    for (int i = 0; i < 2; ++i)
    {
        makeKey (variationKeys[static_cast<size_t> (i)], { 770 + i * 42, 162, 38, 26 }, i == 0 ? "A" : "B", -1, 13.0f);
        variationKeys[static_cast<size_t> (i)].onClick = [this, i] { setChoice ("variation", i); };
    }
    targets.push_back ({ paramIndex ("variation"), { 766, 159, 88, 32 } });

    makeKey (playKey, { 770, 198, 80, 28 }, "PLAY", paramIndex ("play"));
    makeKey (seqKey, { 770, 232, 80, 28 }, "SEQ ON", paramIndex ("seqSound"));
    playKey.onClick = [this] { setToggle ("play", ! playKey.getToggleState()); };
    seqKey.onClick = [this] { setToggle ("seqSound", ! seqKey.getToggleState()); };

    // ── FEEL ──
    for (int i = 0; i < hdm::kNumFeels; ++i)
    {
        makeKey (feelKeys[static_cast<size_t> (i)], { kFeelKeyX + i * kFeelKeyPitch, kFeelKeyY, kFeelKeyW, kFeelKeyH }, hdm::kFeelNames[i], -1, 9.0f);
        feelKeys[static_cast<size_t> (i)].onClick = [this, i] { setChoice ("feel", i); };
    }
    targets.push_back ({ paramIndex ("feel"), { kFeelKeyX - 4, kFeelKeyY - 3, 4 * kFeelKeyPitch + kFeelKeyW + 8, kFeelKeyH + 6 } });
    feelKeys[0].setTooltip ("Timing feel: AHEAD pushes, BEHIND lays back, LAID BACK drags the snare, DRAG lags more");

    monitor.setBounds (kMonitorArea);
    canvas.addAndMakeVisible (monitor);

    addKnob ("depth",  { 488, 154, 62, 110 }, 52, colour::arcFeel);
    addKnob ("swing",  { 552, 154, 62, 110 }, 52, colour::arcFeel);
    addKnob ("loose",  { 616, 154, 62, 110 }, 52, colour::arcFeel);
    addKnob ("volume", { 680, 154, 62, 110 }, 52, colour::arcMain);
    addKnob ("tempo",  { 742, 24, 108, 110 }, 84, colour::arcMain);

    // ── 楽器(パッド・つまみ2つ・スライダー・ミュート) ──
    static const char* const tuneIds[hdm::kNumTracks]  = { "kickTune", "snareTune", "hatTune", "cymbalTune", "clavesTune", "maracasTune", "congaTune", "bellTune" };
    static const char* const decayIds[hdm::kNumTracks] = { "kickDecay", "snareDecay", "hatDecay", "cymbalDecay", "clavesDecay", "maracasDecay", "congaDecay", "bellDecay" };
    for (int t = 0; t < hdm::kNumTracks; ++t)
    {
        const int x = kStripX + t * kStripW;
        stripAreas[static_cast<size_t> (t)] = { x, kStripY, kStripW, 246 };

        auto& pad = pads[static_cast<size_t> (t)];
        makeKey (pad, { x + 6, kStripY + 2, 64, 21 }, juce::String (hdm::kTrackNames[t]).toUpperCase(), kLearnPadBase + t, 10.0f);
        pad.lamp = false;
        pad.accent = trackColours[t];
        pad.onClick = [this, t] { processor.triggerFromUi (t); };
        pad.setClickingTogglesState (false);

        addKnob (tuneIds[t],  { x + 1, kStripY + 34, 37, 56 }, 36, trackColours[t]);
        addKnob (decayIds[t], { x + 38, kStripY + 34, 37, 56 }, 36, trackColours[t]);
        addFader (t, { x + 20, kStripY + 98, 36, 114 });

        auto& mute = muteButtons[static_cast<size_t> (t)];
        mute.lamp = false;
        mute.text = "M";
        mute.fontSize = 10.0f;
        mute.setBounds (x + 21, kStripY + 222, 34, 19);
        mute.onClick = [this, t] { processor.setMuted (t, ! processor.isMuted (t)); };
        canvas.addAndMakeVisible (mute);
    }
    refreshPadTexts();

    // ── SOUND / SPACE ──
    {
        int i = 0;
        for (auto* id : { "warm", "wobble", "rot", "cheap", "hiss", "muffle" })
        {
            addKnob (id, { 676 + (i % 3) * 58, 304 + (i / 3) * 56, 58, 56 }, 36, colour::arcSound);
            ++i;
        }
        i = 0;
        for (auto* id : { "dlyTime", "dlyFb", "dlyMix", "revSize", "revMix" })
        {
            addKnob (id, { 676 + (i % 3) * 58, 440 + (i / 3) * 56, 58, 56 }, 36, colour::arcSpace);
            ++i;
        }
    }

    // ── キット(音色セット) ──
    fillKitBox();
    shownKit = processor.getCurrentKit();
    kitBox.setSelectedId (shownKit + 1, juce::dontSendNotification);
    kitPrevious.setBounds (554, 48, 24, 28);  kitBox.setBounds (582, 48, 124, 28);  kitNext.setBounds (710, 48, 24, 28);
    kitBox.onChange = [this] { if (kitBox.getSelectedId() > 0) processor.loadKit (kitBox.getSelectedId() - 1); };
    kitPrevious.onClick = [this] { stepKit (-1); };
    kitNext.onClick = [this] { stepKit (1); };
    kitBox.setJustificationType (juce::Justification::centredLeft);
    for (auto* c : std::initializer_list<juce::Component*> { &kitBox, &kitPrevious, &kitNext })
        canvas.addAndMakeVisible (*c);

    // ── MIDI LEARN / DRAG MIDI ──
    learnButton.setButtonText ("MIDI LEARN");
    learnButton.setBounds (554, 90, 86, 22);
    learnButton.onClick = [this] { setLearnMode (! learnMode); };
    canvas.addAndMakeVisible (learnButton);

    midiDragButton.setButtonText ("DRAG MIDI");
    midiDragButton.setBounds (648, 90, 86, 22);
    midiDragButton.setTooltip ("Drag this into a DAW track. Click to save to the desktop.");
    midiDragButton.makeFile = [this]
    {
        return processor.exportPatternMidi (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Hidamari"));
    };
    midiDragButton.onClick = [this]
    {
        const auto file = processor.exportPatternMidi (juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
        noticeText = file.existsAsFile() ? "saved: " + file.getFileName() : "could not save";
        noticeTicks = 120;
        canvas.repaint();
    };
    canvas.addAndMakeVisible (midiDragButton);

    overlay.setBounds (0, 140, kWidth, kHeight - 140);
    canvas.addChildComponent (overlay);

    setResizable (true, true);
    setResizeLimits (kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (kWidth) / kHeight);
    setSize (kWidth, kHeight);
    startTimerHz (30);
}

HidamariEditor::~HidamariEditor()
{
    stopTimer();
    processor.setLearnTarget (-1);
    juce::PopupMenu::dismissAllActiveMenus();
    setLookAndFeel (nullptr);
}

void HidamariEditor::makeKey (KeyButton& key, juce::Rectangle<int> area, const juce::String& text, int learnTarget, float fontSize)
{
    key.text = text;
    key.fontSize = fontSize;
    key.setBounds (area);
    key.setClickingTogglesState (false);
    if (learnTarget >= 0)
    {
        key.onRightClick = [this, learnTarget] { showLearnMenu (learnTarget); };
        targets.push_back ({ learnTarget, area.expanded (3, 2) });
    }
    else
    {
        // リズム・A/B・ノリは、グループ全体で 1 つのつまみ(rhythm / variation / feel)として割り当てる
        const auto isIn = [&key] (const auto& keys) { for (const auto& k : keys) if (&k == &key) return true; return false; };
        const int group = isIn (rhythmKeys) ? paramIndex ("rhythm") : (isIn (variationKeys) ? paramIndex ("variation") : paramIndex ("feel"));
        key.onRightClick = [this, group] { showLearnMenu (group); };
    }
    canvas.addAndMakeVisible (key);
}

void HidamariEditor::setChoice (const char* id, int index)
{
    if (auto* parameter = processor.state.getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (index)));
        parameter->endChangeGesture();
    }
}

void HidamariEditor::setToggle (const char* id, bool on)
{
    if (auto* parameter = processor.state.getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (on ? 1.0f : 0.0f);
        parameter->endChangeGesture();
    }
}

void HidamariEditor::addKnob (const char* id, juce::Rectangle<int> cell, int knobHeight, juce::Colour accent)
{
    const hdm::ParamInfo* info = nullptr;
    for (const auto& candidate : hdm::kParams)
        if (juce::String (candidate.id) == id) info = &candidate;
    jassert (info != nullptr);

    auto knob = std::make_unique<Knob>();
    auto& slider = knob->slider;
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setBounds (cell.withHeight (knobHeight).reduced (cell.getWidth() < 50 ? 1 : 4, 0));
    canvas.addAndMakeVisible (slider);
    knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, id, slider);
    slider.setPopupDisplayEnabled (true, true, &canvas);
    slider.setDoubleClickReturnValue (true, static_cast<double> (info->def));

    const int index = paramIndex (id);
    slider.onRightClick = [this, index] { showLearnMenu (index); };
    targets.push_back ({ index, cell.reduced (1, 0) });

    captions.emplace_back (info, cell.withTrimmedTop (knobHeight + 1).withHeight (14));
    knobs.push_back (std::move (knob));
}

void HidamariEditor::addFader (int track, juce::Rectangle<int> area)
{
    static const char* const ids[hdm::kNumTracks] = { "kickLevel", "snareLevel", "hatLevel", "cymbalLevel", "clavesLevel", "maracasLevel", "congaLevel", "bellLevel" };
    const auto* info = &hdm::kParams[paramIndex (ids[track])];

    auto fader = std::make_unique<Knob>();
    auto& slider = fader->slider;
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setColour (juce::Slider::trackColourId, trackColours[track]);
    slider.setBounds (area);
    canvas.addAndMakeVisible (slider);
    fader->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, ids[track], slider);
    slider.setPopupDisplayEnabled (true, true, &canvas);
    slider.setDoubleClickReturnValue (true, static_cast<double> (info->def));

    const int index = paramIndex (ids[track]);
    slider.onRightClick = [this, index] { showLearnMenu (index); };
    targets.push_back ({ index, area.expanded (6, 2) });
    faders.push_back (std::move (fader));
}

void HidamariEditor::refreshPadTexts() {}

void HidamariEditor::fillKitBox()
{
    // 分類ごとに1列ずつ並べる
    auto* menu = kitBox.getRootMenu();
    for (int category = 0; category < hdm::kNumKitCategories; ++category)
    {
        if (category > 0) menu->addColumnBreak();
        menu->addSectionHeader (hdm::kKitCategoryNames[category]);
        for (int i = 0; i < hdm::kNumKits; ++i)
            if (hdm::getKit (i).category == category)
            {
                menu->addItem (i + 1, utf8 (hdm::getKit (i).name));
                kitOrder.push_back (i);
            }
    }
}

void HidamariEditor::stepKit (int delta)
{
    const int count = static_cast<int> (kitOrder.size());
    int position = 0;
    for (int i = 0; i < count; ++i)
        if (kitOrder[static_cast<size_t> (i)] == processor.getCurrentKit()) position = i;
    processor.loadKit (kitOrder[static_cast<size_t> ((position + delta + count) % count)]);
}

// ───────────── MIDI LEARN ─────────────
void HidamariEditor::setLearnMode (bool shouldLearn)
{
    learnMode = shouldLearn;
    processor.setLearnTarget (-1);
    waitingFor = -1;
    messageTicks = 0;
    learnButton.setButtonText (learnMode ? "DONE" : "MIDI LEARN");
    learnButton.setToggleState (learnMode, juce::dontSendNotification);
    overlay.setInterceptsMouseClicks (learnMode, false);
    overlay.setVisible (learnMode);
    overlay.toFront (false);
    canvas.repaint();
}

juce::String HidamariEditor::targetName (int target) const
{
    if (target >= kLearnPadBase) return juce::String (hdm::kTrackNames[target - kLearnPadBase]) + " pad";
    return juce::String (hdm::kParams[target].label);
}

void HidamariEditor::showLearnMenu (int target)
{
    const bool isPad = target >= kLearnPadBase;
    const int assigned = isPad ? processor.getMidiMap().noteFor (target - kLearnPadBase) : processor.getMidiMap().ccFor (target);
    juce::String header = targetName (target);
    if (assigned >= 0) header << (isPad ? "  (" + MidiMap::noteName (assigned) + ")" : "  (CC " + juce::String (assigned) + ")");

    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    menu.addSectionHeader (header);
    menu.addItem (1, "midi learn");
    menu.addItem (2, "remove assignment", assigned >= 0);
    menu.addSeparator();
    menu.addItem (3, "reset all assignments");

    juce::Component::SafePointer<HidamariEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withParentComponent (&canvas).withMousePosition(),
                        [safe, target, isPad] (int result)
                        {
                            if (safe == nullptr) return;
                            if (result == 1) safe->processor.setLearnTarget (target);
                            if (result == 2)
                            {
                                if (isPad) safe->processor.getMidiMap().removeNote (target - kLearnPadBase);
                                else       safe->processor.getMidiMap().remove (target);
                            }
                            if (result == 3) safe->processor.getMidiMap().clear();
                        });
}

void HidamariEditor::overlayClicked (const juce::MouseEvent& e)
{
    const auto point = e.getPosition() + overlay.getPosition();
    for (const auto& target : targets)
        if (target.area.contains (point))
        {
            if (e.mods.isPopupMenu()) { showLearnMenu (target.target); return; }
            processor.setLearnTarget (target.target);
            messageTicks = 0;
            return;
        }
}

void HidamariEditor::paintOverlay (juce::Graphics& g)
{
    const float pulse = 0.5f + 0.5f * std::sin (time * 7.0f);
    for (const auto& target : targets)
    {
        const bool waiting = target.target == waitingFor;
        if (! waiting && ! learnMode) continue;
        const auto area = (target.area - overlay.getPosition()).toFloat().reduced (1.0f);
        if (waiting)
        {
            g.setColour (colour::tomato.withAlpha (0.12f + 0.20f * pulse));
            g.fillRoundedRectangle (area, 6.0f);
        }
        g.setColour (waiting ? colour::tomato : colour::hint.withAlpha (0.60f));
        g.drawRoundedRectangle (area, 6.0f, waiting ? 2.0f : 1.0f);
    }
}

juce::String HidamariEditor::statusText() const
{
    if (noticeTicks > 0) return noticeText;
    if (waitingFor >= kLearnPadBase) return targetName (waitingFor) + ": hit a pad";
    if (waitingFor >= 0)             return targetName (waitingFor) + ": turn a knob";
    if (messageTicks > 0 && assignedTarget >= 0)
    {
        if (assignedTarget >= kLearnPadBase)
        {
            const int note = processor.getMidiMap().noteFor (assignedTarget - kLearnPadBase);
            if (note >= 0) return juce::String (hdm::kTrackNames[assignedTarget - kLearnPadBase]) + " = " + MidiMap::noteName (note);
        }
        else
        {
            const int cc = processor.getMidiMap().ccFor (assignedTarget);
            if (cc >= 0) return juce::String (hdm::kParams[assignedTarget].label) + " = CC " + juce::String (cc);
        }
    }
    if (learnMode) return "click a knob or a pad";
    return juce::String (hdm::getRhythm (processor.getRhythmIndex()).name) + (processor.getVariation() > 0 ? "  B" : "  A");
}

juce::String HidamariEditor::detailText() const
{
    if (learnMode || waitingFor >= 0 || noticeTicks > 0) return "right-click: remove / reset";
    const int feel = juce::jlimit (0, hdm::kNumFeels - 1, juce::roundToInt (processor.state.getRawParameterValue ("feel")->load()));
    const double host = processor.hostTempo.load (std::memory_order_relaxed);
    const bool synced = processor.hostPlaying.load (std::memory_order_relaxed) && host > 0.0;
    const int bpm = synced ? juce::roundToInt (host) : juce::roundToInt (processor.state.getRawParameterValue ("tempo")->load());
    return juce::String (hdm::kFeelNames[feel]) + "   " + juce::String (bpm) + (synced ? " bpm (DAW)" : " bpm");
}

// ───────────── 描画 ─────────────
void HidamariEditor::paint (juce::Graphics& g) { g.fillAll (colour::woodDark); }

void HidamariEditor::paintCanvas (juce::Graphics& g)
{
    g.drawImageAt (background, 0, 0);

    const auto engrave = [&g] (const juce::String& text, juce::Rectangle<int> area, juce::Justification j, juce::Colour c)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawText (text, area.translated (0, 1), j, false);
        g.setColour (c);
        g.drawText (text, area, j, false);
    };

    // ロゴ(日だまりの円の右)
    g.setFont (font (27.0f, juce::Font::bold).withExtraKerningFactor (0.16f));
    engrave ("HIDAMARI", { 106, 52, 160, 34 }, juce::Justification::centredLeft, colour::ink);
    g.setFont (font (9.0f, juce::Font::bold).withExtraKerningFactor (0.30f));
    engrave ("RHYTHM BOX", { 108, 86, 150, 14 }, juce::Justification::centredLeft, colour::soft);

    // 液晶風の窓: 1行目 = リズムの名前(または MIDI LEARN の案内)、2行目 = ノリとテンポ
    {
        const auto window = kDisplayArea.toFloat();
        drawDisplayWindow (g, window);
        const auto line1 = statusText().toUpperCase();
        const auto line2 = detailText().toUpperCase();
        const auto a = juce::Rectangle<int> (kDisplayArea.getX() + 14, kDisplayArea.getY() + 8, kDisplayArea.getWidth() - 24, 28);
        const auto b = juce::Rectangle<int> (kDisplayArea.getX() + 14, kDisplayArea.getY() + 38, kDisplayArea.getWidth() - 24, 14);
        g.setFont (mono (line1.length() > 16 ? 13.0f : 19.0f));
        g.setColour (colour::lcdText.withAlpha (0.10f));
        g.drawText (line1, a.translated (1, 1), juce::Justification::centredLeft);
        g.setColour (colour::lcdText);
        g.drawText (line1, a, juce::Justification::centredLeft);
        g.setFont (mono (11.0f));
        g.setColour (colour::lcdText.withAlpha (0.75f));
        g.drawText (line2, b, juce::Justification::centredLeft);

        // 出力の大きさ(12個の小さな目盛り)。窓の下のふち
        const int lit = juce::roundToInt (level * 12.0f);
        for (int i = 0; i < 12; ++i)
        {
            const float lx = window.getX() + 14.0f + static_cast<float> (i) * 9.0f;
            g.setColour (i < lit ? colour::lcdText : colour::lcdLine.withAlpha (0.8f));
            g.fillRect (lx, window.getBottom() - 11.0f, 6.0f, 3.0f);
        }
    }

    g.setFont (font (9.0f, juce::Font::bold).withExtraKerningFactor (0.24f));
    engrave ("KIT", { 556, 32, 60, 14 }, juce::Justification::centredLeft, colour::soft);

    // 大見出し: 小さな大文字 + 細い線(割り当てた CC があれば添える)
    const auto section = [&] (const juce::String& title, int x1, int x2, int y, const char* id = nullptr)
    {
        juce::String text = title;
        if (id != nullptr)
        {
            const int cc = processor.getMidiMap().ccFor (paramIndex (id));
            if (cc >= 0) text << "   CC " << juce::String (cc);
        }
        g.setFont (font (10.0f, juce::Font::bold).withExtraKerningFactor (0.24f));
        const float width = static_cast<float> (juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text)) + 10.0f;
        engrave (text, { x1, y - 8, static_cast<int> (width), 16 }, juce::Justification::centredLeft, colour::ink);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (static_cast<float> (x1) + width, static_cast<float> (y) - 0.5f, static_cast<float> (x2 - x1) - width, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (static_cast<float> (x1) + width, static_cast<float> (y) + 0.5f, static_cast<float> (x2 - x1) - width, 1.0f);
    };
    section ("FEEL", 44, 480, 148, "feel");
    section ("GROOVE", 488, 752, 148);
    section ("VAR / RUN", 764, 856, 148, "variation");
    section ("INSTRUMENTS", 44, 664, 288);
    section ("SOUND", 676, 856, 288);
    section ("SPACE", 676, 856, 426);
    section ("RHYTHM", 44, 856, 560, "rhythm");

    // 再生の状態
    {
        const bool synced = processor.hostPlaying.load (std::memory_order_relaxed);
        const bool free = processor.state.getRawParameterValue ("play")->load() > 0.5f;
        g.setFont (font (9.0f, juce::Font::bold).withExtraKerningFactor (0.14f));
        g.setColour (colour::hint);
        g.drawText (synced ? "SYNCED TO DAW" : (free ? "FREE RUN" : ""), 728, 266, 122, 12, juce::Justification::centredRight);
    }

    // 楽器ごとの区切り線とノート名
    for (int t = 0; t < hdm::kNumTracks; ++t)
    {
        const auto area = stripAreas[static_cast<size_t> (t)];
        if (t > 0)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRect (area.getX(), area.getY() + 2, 1, area.getHeight() - 8);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (area.getX() + 1, area.getY() + 2, 1, area.getHeight() - 8);
        }
        const int note = processor.getMidiMap().noteFor (t);
        g.setColour (colour::soft);
        g.setFont (font (8.5f, juce::Font::bold).withExtraKerningFactor (0.1f));
        g.drawText (note >= 0 ? MidiMap::noteName (note) : juce::String ("-"), area.getX() + 6, area.getY() + 24, 64, 10, juce::Justification::centred);
    }

    // つまみの名前(下)と、補足(CC 番号・DAW のテンポ)
    for (const auto& [info, area] : captions)
    {
        g.setColour (colour::ink);
        g.setFont (font (9.0f, juce::Font::bold).withExtraKerningFactor (0.12f));
        g.drawText (shortLabel (info->label), area.withHeight (13), juce::Justification::centred, false);

        juce::String detail;
        if (juce::String (info->id) == "tempo")
        {
            const double host = processor.hostTempo.load (std::memory_order_relaxed);
            if (host > 0.0) detail = "DAW " + juce::String (juce::roundToInt (host));
        }
        const int cc = processor.getMidiMap().ccFor (paramIndex (info->id));
        if (cc >= 0) detail << (detail.isEmpty() ? "" : "  /  ") << "CC " << cc;
        if (detail.isNotEmpty())
        {
            g.setColour (colour::hint);
            g.setFont (font (8.5f, juce::Font::bold));
            g.drawText (detail, area.translated (0, 12).withHeight (12), juce::Justification::centred, false);
        }
    }

    // スライダーの CC 番号(つまみの下)
    {
        static const char* const ids[hdm::kNumTracks] = { "kickLevel", "snareLevel", "hatLevel", "cymbalLevel", "clavesLevel", "maracasLevel", "congaLevel", "bellLevel" };
        for (int t = 0; t < hdm::kNumTracks; ++t)
        {
            const int cc = processor.getMidiMap().ccFor (paramIndex (ids[t]));
            if (cc < 0) continue;
            const auto area = stripAreas[static_cast<size_t> (t)];
            g.setColour (colour::hint);
            g.setFont (font (8.5f, juce::Font::bold));
            g.drawText ("CC " + juce::String (cc), area.getX(), area.getY() + 212, area.getWidth(), 10, juce::Justification::centred);
        }
    }

}

// リズムの窓: 楽器ごとの段に、音の位置を点で描く。拍(縦の線)からのずれが、そのまま点の位置に出る
void HidamariEditor::paintMonitor (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    drawDisplayWindow (g, bounds);

    const auto pattern = processor.getCurrentPattern();
    const int length = processor.getPatternLength();
    const int perBeat = processor.getStepsPerBeat();
    const int current = processor.shownStep.load (std::memory_order_relaxed);
    const int feel = juce::jlimit (0, hdm::kNumFeels - 1, juce::roundToInt (processor.state.getRawParameterValue ("feel")->load()));
    const float depth = processor.state.getRawParameterValue ("depth")->load();
    const float swing = processor.state.getRawParameterValue ("swing")->load();

    const float left = 12.0f, right = bounds.getWidth() - 12.0f;
    const float colW = (right - left) / static_cast<float> (hdm::kNumSteps);
    const float top = 7.0f, rowH = (bounds.getHeight() - 14.0f) / static_cast<float> (hdm::kNumTracks);

    // 拍の線(長さの外は暗く)
    for (int s = 0; s <= hdm::kNumSteps; ++s)
    {
        const float x = left + static_cast<float> (s) * colW;
        const bool beat = s % perBeat == 0;
        const bool inside = s <= length;
        g.setColour (colour::lcdText.withAlpha (inside ? (beat ? 0.34f : 0.12f) : 0.05f));
        g.fillRect (x - 0.5f, top, 1.0f, rowH * static_cast<float> (hdm::kNumTracks));
    }

    // いま鳴っているステップ
    if (current >= 0 && current < length)
    {
        g.setColour (colour::lcdText.withAlpha (0.14f));
        g.fillRect (left + static_cast<float> (current) * colW, top - 2.0f, colW, rowH * static_cast<float> (hdm::kNumTracks) + 4.0f);
    }

    for (int t = 0; t < hdm::kNumTracks; ++t)
    {
        const float cy = top + (static_cast<float> (t) + 0.5f) * rowH;
        const float muted = processor.isMuted (t) ? 0.25f : 1.0f;
        g.setColour (colour::lcdLine.withAlpha (0.9f));
        g.fillRect (left, cy - 0.25f, right - left, 0.5f);

        const double offsetSteps = static_cast<double> (hdm::feelOffsetBeats (feel, t, depth)) * perBeat;
        for (int s = 0; s < length; ++s)
        {
            const int v = pattern[static_cast<size_t> (t)][static_cast<size_t> (s)];
            if (v <= 0) continue;
            const float nominal = static_cast<float> (s) + ((s & 1) != 0 ? swing / 3.0f : 0.0f);
            const float x0 = left + (nominal + 0.5f) * colW;                                  // 拍どおりの位置
            const float x1 = left + (nominal + static_cast<float> (offsetSteps) + 0.5f) * colW;   // ノリで動いた位置
            const float radius = v == 1 ? 1.9f : (v == 2 ? 2.7f : 3.4f);
            const auto c = colour::lcdText.withAlpha ((v == 1 ? 0.55f : 1.0f) * muted);

            if (std::fabs (x1 - x0) > 1.2f)
            {
                g.setColour (colour::lcdText.withAlpha (0.35f * muted));
                g.drawLine (x0, cy, x1, cy, 0.8f);
                g.drawEllipse (x0 - 1.6f, cy - 1.6f, 3.2f, 3.2f, 0.7f);
            }
            if (current == s) { g.setColour (colour::lcdText.withAlpha (0.25f * muted)); g.fillEllipse (x1 - radius - 1.5f, cy - radius - 1.5f, radius * 2.0f + 3.0f, radius * 2.0f + 3.0f); }
            g.setColour (c);
            g.fillEllipse (x1 - radius, cy - radius, radius * 2.0f, radius * 2.0f);
        }
    }
}

void HidamariEditor::resized()
{
    canvas.setBounds (0, 0, kWidth, kHeight);
    canvas.setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / kWidth,
                                                       static_cast<float> (getHeight()) / kHeight));
}

void HidamariEditor::timerCallback()
{
    const float target = juce::jlimit (0.0f, 1.0f, processor.outputLevel.load (std::memory_order_relaxed) * 1.6f);
    level += (target > level ? 0.5f : 0.08f) * (target - level);
    time += 1.0f / 30.0f;

    // キットが別の場所(矢印や DAW)で変わったときだけ一覧を合わせる。
    // 毎回上書きすると、一覧で選んだ直後の値が元に戻ってしまう。
    const int kit = processor.getCurrentKit();
    if (kit != shownKit)
    {
        shownKit = kit;
        kitBox.setSelectedId (kit + 1, juce::dontSendNotification);
    }

    // キーの点灯(いまの設定を映す。キーを押したときは、設定が変わってから次の更新で点く)
    const int rhythm = processor.getRhythmIndex();
    for (int i = 0; i < hdm::kNumRhythms; ++i)
        if (rhythmKeys[static_cast<size_t> (i)].getToggleState() != (i == rhythm)) rhythmKeys[static_cast<size_t> (i)].setToggleState (i == rhythm, juce::dontSendNotification);
    const int variation = processor.getVariation();
    for (int i = 0; i < 2; ++i)
        if (variationKeys[static_cast<size_t> (i)].getToggleState() != (i == variation)) variationKeys[static_cast<size_t> (i)].setToggleState (i == variation, juce::dontSendNotification);
    const int feel = juce::jlimit (0, hdm::kNumFeels - 1, juce::roundToInt (processor.state.getRawParameterValue ("feel")->load()));
    for (int i = 0; i < hdm::kNumFeels; ++i)
        if (feelKeys[static_cast<size_t> (i)].getToggleState() != (i == feel)) feelKeys[static_cast<size_t> (i)].setToggleState (i == feel, juce::dontSendNotification);

    const bool playing = processor.state.getRawParameterValue ("play")->load() > 0.5f;
    const bool seq = processor.state.getRawParameterValue ("seqSound")->load() > 0.5f;
    if (playKey.getToggleState() != playing) playKey.setToggleState (playing, juce::dontSendNotification);
    if (seqKey.getToggleState() != seq) seqKey.setToggleState (seq, juce::dontSendNotification);
    playKey.text = playing ? "STOP" : "PLAY";
    seqKey.text = seq ? "SEQ ON" : "SEQ OFF";

    // パッドの光り、ミュートの状態
    for (int t = 0; t < hdm::kNumTracks; ++t)
    {
        const float flash = processor.trackFlash[static_cast<size_t> (t)].load (std::memory_order_relaxed);
        if (std::abs (flash - flashShown[static_cast<size_t> (t)]) > 0.02f || (flash < 0.001f && flashShown[static_cast<size_t> (t)] > 0.001f))
        {
            flashShown[static_cast<size_t> (t)] = flash;
            pads[static_cast<size_t> (t)].flash = flash;
            pads[static_cast<size_t> (t)].repaint();
        }
        muteButtons[static_cast<size_t> (t)].setToggleState (processor.isMuted (t), juce::dontSendNotification);
    }

    // MIDI LEARN の状態を画面に反映する
    const int waiting = processor.getLearnTarget();
    const int mapVersion = processor.getMidiMap().getVersion();
    bool redrawAll = false;
    if (waiting != waitingFor)
    {
        if (waiting < 0 && waitingFor >= 0)
        {
            const bool assigned = waitingFor >= kLearnPadBase ? processor.getMidiMap().noteFor (waitingFor - kLearnPadBase) >= 0
                                                              : processor.getMidiMap().ccFor (waitingFor) >= 0;
            if (assigned) { assignedTarget = waitingFor; messageTicks = 90; }
        }
        waitingFor = waiting;
        overlay.setVisible (learnMode || waitingFor >= 0);
        overlay.toFront (false);
        redrawAll = true;
    }
    if (mapVersion != shownMapVersion) { shownMapVersion = mapVersion; redrawAll = true; }
    if (messageTicks > 0 && --messageTicks == 0) redrawAll = true;
    if (noticeTicks > 0 && --noticeTicks == 0) redrawAll = true;
    if (overlay.isVisible()) overlay.repaint();

    // リズム・ノリ・ミュートが変わったときは、止まっていてもリズムの窓と表示窓に反映する
    int hash = rhythm * 31 + variation;
    hash = hash * 31 + feel;
    hash = hash * 31 + juce::roundToInt (processor.state.getRawParameterValue ("depth")->load() * 100.0f);
    hash = hash * 31 + juce::roundToInt (processor.state.getRawParameterValue ("swing")->load() * 100.0f);
    hash = hash * 31 + juce::roundToInt (processor.state.getRawParameterValue ("tempo")->load());
    for (int t = 0; t < hdm::kNumTracks; ++t) hash = hash * 31 + (processor.isMuted (t) ? 7 : 3);
    if (hash != shownMonitorHash) { shownMonitorHash = hash; monitor.repaint(); redrawAll = true; }

    const int step = processor.shownStep.load (std::memory_order_relaxed);
    if (step != paintedStep) { paintedStep = step; monitor.repaint(); }

    if (redrawAll) canvas.repaint();
    else
    {
        canvas.repaint (264, 52, 76, 34);                         // レベル表示
        canvas.repaint (kDisplayArea.expanded (2));               // 表示窓(DAW のテンポの変化など)
        canvas.repaint (700, 216, 156, 14);                       // synced to DAW の表示
    }
}
