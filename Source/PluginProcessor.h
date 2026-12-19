// DAW とやりとりする部分
#pragma once
#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Engine.h"
#include "Presets.h"
#include "MidiMap.h"

class HidamariProcessor final : public juce::AudioProcessor
{
public:
    HidamariProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Hidamari"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 10.0; }

    // DAW から見える「プログラム」はキット(音色セット)
    int getNumPrograms() override    { return hdm::kNumKits; }
    int getCurrentProgram() override { return currentKit.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // 画面からキットを選んだとき(音色の項目だけを書き換える。音量のスライダーは残す)
    void loadKit (int index);
    int getCurrentKit() const { return currentKit.load(); }

    // 画面から内蔵リズムを選んだとき(リズムの種類と、そのリズムに合う TEMPO を入れる。A/B は残す)
    void loadRhythm (int index);
    int getRhythmIndex() const;
    int getVariation() const;

    // いまのリズムの表(0=なし 1=弱 2=ふつう 3=アクセント)と、1小節のステップ数・1拍あたりのステップ数
    hdm::Pattern getCurrentPattern() const;
    int getPatternLength() const;
    int getStepsPerBeat() const;

    // 楽器のミュート
    bool isMuted (int track) const { return (muteMask.load() >> track) & 1; }
    void setMuted (int track, bool shouldMute);

    // 画面のパッドを押した(次の音の処理で鳴る)
    void triggerFromUi (int track) { uiTriggers.fetch_or (1 << track); }

    // MIDI LEARN: 対象(つまみの番号、または kLearnPadBase + トラック番号)が、次に届く CC / ノートを覚える。-1 で中止
    void setLearnTarget (int target) { learnTarget = target; }
    int getLearnTarget() const       { return learnTarget.load(); }
    MidiMap& getMidiMap()            { return *midiMap; }

    // いまのリズム(ノリのずれも含めて)を MIDI ファイル(1小節)として書き出す。ドラッグ&ドロップ用
    juce::File exportPatternMidi (const juce::File& folder) const;

    juce::AudioProcessorValueTreeState state;

    // 画面表示用(音の処理から書き、画面から読む)
    std::atomic<float> outputLevel { 0.0f };
    std::atomic<double> hostTempo { 0.0 };   // DAW のテンポ。分からないときは 0
    std::atomic<bool> hostPlaying { false }; // DAW が再生中か
    std::atomic<int> shownStep { -1 };       // いま鳴っているステップ(止まっていれば -1)
    std::array<std::atomic<float>, hdm::kNumTracks> trackFlash {};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float rawValue (const char* id) const;
    void updateEngineParams();
    void updateTransport();
    void handleMidi (const juce::MidiMessage&);
    bool handleMappedController (int cc, int value);
    void handleNoteOn (int note, float velocity);
    void pushPatternToEngine();

    hdm::Engine engine;
    std::array<std::atomic<float>*, hdm::kNumParams> rawValues {};
    std::array<juce::RangedAudioParameter*, hdm::kNumParams> parameters {};

    std::atomic<int> currentKit { 0 };
    std::atomic<int> muteMask { 0 };
    std::atomic<int> uiTriggers { 0 };
    int shownRhythmKey = -1;   // エンジンに渡したリズム(種類 × A/B)。変わったときだけ表を作り直す

    // MIDI 出力: 鳴らした音のノートオフを少しあとで送る(ブロックをまたぐ分も覚える)
    struct PendingOff { int note; int remaining; };
    std::array<PendingOff, 96> pendingOffs {};
    int pendingOffCount = 0;
    double currentSampleRate = 44100.0;

    juce::SharedResourcePointer<MidiMap> midiMap;
    std::atomic<int> learnTarget { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HidamariProcessor)
};
