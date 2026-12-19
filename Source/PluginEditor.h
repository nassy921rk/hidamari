// プラグインの画面
#pragma once
#include <array>
#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// 色や、つまみ・スライダー・キーの見た目(木の箱 + 金属のパネル + 黒いつまみ + 暗い表示窓)
class BoxLook final : public juce::LookAndFeel_V4
{
public:
    BoxLook();
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu (juce::ComboBox&, juce::Label&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

// 右クリックを MIDI LEARN のメニューに使うための部品
template <typename Base>
struct RightClickable final : public Base
{
    using Base::Base;
    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
        Base::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Base::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) Base::mouseUp (e); }
};

// プラスチックのキー(押すと沈む)。リズム名・ノリ・A/B・PLAY などに使う。
//   lamp = true のときは、押されている間(選ばれている間)、左のランプが灯る
struct KeyButton final : public juce::Button
{
    KeyButton() : juce::Button ({}) {}

    std::function<void()> onRightClick;
    juce::String text;
    juce::Colour accent;        // パッドの色の札・光り
    bool lamp = true;
    float flash = 0.0f;         // パッドが鳴った瞬間の光り(0〜1)
    float fontSize = 10.5f;

    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
        juce::Button::mouseDown (e);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Button::mouseUp (e); }
};

// いまのリズムを DAW のトラックへドラッグして渡すボタン。
// クリックだけなら、デスクトップにファイルを保存する
struct MidiDragButton final : public juce::TextButton
{
    std::function<juce::File()> makeFile;

    void mouseDown (const juce::MouseEvent& e) override { dragged = false; TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragged && e.getDistanceFromDragStart() > 6 && makeFile)
        {
            const auto file = makeFile();
            if (file.existsAsFile())
            {
                dragged = true;
                juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
            }
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragged) { dragged = false; setState (buttonNormal); return; }
        TextButton::mouseUp (e);
    }
    bool dragged = false;
};

class HidamariEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HidamariEditor (HidamariProcessor&);
    ~HidamariEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        RightClickable<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    // MIDI LEARN で選べる場所(つまみ1つ、またはパッド1つ)
    struct Target
    {
        int target;      // つまみの番号、または kLearnPadBase + トラック番号
        juce::Rectangle<int> area;
    };

    // リズムの形を見せる窓: 楽器ごとの段に、音の位置を点で描く。ノリのずれ(前ノリ・後ノリ)も点の位置に出る
    struct Monitor final : public juce::Component
    {
        explicit Monitor (HidamariEditor& e) : owner (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { owner.paintMonitor (g, getLocalBounds().toFloat()); }
        HidamariEditor& owner;
    };

    // MIDI LEARN 中に重ねて表示する枠。learn モードではクリックを受け取る
    struct Overlay final : public juce::Component
    {
        explicit Overlay (HidamariEditor& e) : owner (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { owner.paintOverlay (g); }
        void mouseDown (const juce::MouseEvent& e) override { owner.overlayClicked (e); }
        HidamariEditor& owner;
    };

    // 背景・見出しを描き、すべての部品を載せる土台(拡大縮小はここにかける)
    struct Canvas final : public juce::Component
    {
        explicit Canvas (HidamariEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintCanvas (g); }
        HidamariEditor& owner;
    };

    void paintCanvas (juce::Graphics&);
    void paintMonitor (juce::Graphics&, juce::Rectangle<float>);
    void timerCallback() override;

    void addKnob (const char* id, juce::Rectangle<int> cell, int knobHeight, juce::Colour accent);
    void addFader (int track, juce::Rectangle<int> area);
    void makeKey (KeyButton& key, juce::Rectangle<int> area, const juce::String& text, int learnTarget, float fontSize = 10.5f);
    void setChoice (const char* id, int index);
    void setToggle (const char* id, bool on);
    void fillKitBox();
    void stepKit (int delta);
    void refreshPadTexts();

    void setLearnMode (bool shouldLearn);
    void showLearnMenu (int target);
    void paintOverlay (juce::Graphics&);
    void overlayClicked (const juce::MouseEvent&);
    juce::String statusText() const;
    juce::String detailText() const;
    juce::String targetName (int target) const;

    HidamariProcessor& processor;
    BoxLook look;
    Canvas canvas { *this };
    Monitor monitor { *this };

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Knob>> faders;
    std::vector<std::pair<const hdm::ParamInfo*, juce::Rectangle<int>>> captions;

    // リズムのキー(16)、A/B、ノリ(5)、PLAY、SEQ
    std::array<KeyButton, hdm::kNumRhythms> rhythmKeys;
    std::array<KeyButton, 2> variationKeys;
    std::array<KeyButton, hdm::kNumFeels> feelKeys;
    KeyButton playKey, seqKey;
    MidiDragButton midiDragButton;
    juce::String noticeText;   // 一時的に表示窓へ出す案内
    int noticeTicks = 0;

    // 楽器ごとのパッド(押すと鳴る)とミュート
    std::array<KeyButton, hdm::kNumTracks> pads;
    std::array<KeyButton, hdm::kNumTracks> muteButtons;
    std::array<juce::Rectangle<int>, hdm::kNumTracks> stripAreas;

    juce::ComboBox kitBox;
    int shownKit = 0;   // 一覧に反映ずみの番号
    juce::TextButton kitPrevious { "<" }, kitNext { ">" };
    std::vector<int> kitOrder;   // 一覧に並ぶ順(矢印ボタンもこの順で進む)

    juce::TextButton learnButton { "midi learn" };
    Overlay overlay { *this };
    std::vector<Target> targets;
    bool learnMode = false;
    int waitingFor = -1, shownMapVersion = -1, assignedTarget = -1, messageTicks = 0;

    int paintedStep = -2;
    int shownMonitorHash = -1;   // リズム・ノリ・ミュートが変わったか調べる(停止中でも窓を更新するため)

    juce::Image background;      // 木の箱 + 金属のパネル(最初に1回だけ作る)
    float level = 0.0f, time = 0.0f;
    std::array<float, hdm::kNumTracks> flashShown {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HidamariEditor)
};
