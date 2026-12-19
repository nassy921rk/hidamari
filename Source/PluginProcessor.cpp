#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

juce::String formatValue (const hdm::ParamInfo& info, float v)
{
    const juce::String unit (info.unit);
    if (unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    if (unit == "ms") return juce::String (juce::roundToInt (v)) + " ms";
    if (unit == "bpm") return juce::String (juce::roundToInt (v)) + " bpm";
    return juce::String (juce::roundToInt (v * 100.0f)) + " %";
}

float parseValue (const hdm::ParamInfo& info, const juce::String& text)
{
    const juce::String unit (info.unit);
    const float v = text.getFloatValue();
    if (unit == "Hz") return text.toLowerCase().contains ("k") ? v * 1000.0f : v;
    if (unit.isEmpty()) return v / 100.0f;
    return v;
}

juce::StringArray feelChoices()
{
    juce::StringArray choices;
    for (int i = 0; i < hdm::kNumFeels; ++i) choices.add (hdm::kFeelNames[i]);
    return choices;
}

juce::StringArray rhythmChoices()
{
    juce::StringArray choices;
    for (int i = 0; i < hdm::kNumRhythms; ++i) choices.add (hdm::getRhythm (i).name);
    return choices;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout HidamariProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto defaults = hdm::getKitParams (0);

    for (const auto& info : hdm::kParams)
    {
        const juce::String key (info.id);
        const juce::ParameterID id { key, 1 };
        const juce::String name (info.label);
        const float initial = key == "tempo" ? hdm::getRhythm (0).tempo : defaults.*info.field;

        if (key == "feel")
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, feelChoices(), juce::roundToInt (initial)));
            continue;
        }
        if (key == "rhythm")
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, rhythmChoices(), juce::roundToInt (initial)));
            continue;
        }
        if (key == "variation")
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, juce::StringArray { "A", "B" }, juce::roundToInt (initial)));
            continue;
        }
        if (key == "play" || key == "seqSound")
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id, name, initial > 0.5f));
            continue;
        }

        juce::NormalisableRange<float> range (info.min, info.max);
        if (info.mid > 0.0f) range.setSkewForCentre (info.mid);

        const auto attributes = juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([&info] (float v, int) { return formatValue (info, v); })
            .withValueFromStringFunction ([&info] (const juce::String& t) { return parseValue (info, t); });

        layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, range, initial, attributes));
    }
    return layout;
}

HidamariProcessor::HidamariProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "HIDAMARI", createLayout())
{
    for (int i = 0; i < hdm::kNumParams; ++i)
    {
        rawValues[static_cast<size_t> (i)] = state.getRawParameterValue (hdm::kParams[i].id);
        parameters[static_cast<size_t> (i)] = state.getParameter (hdm::kParams[i].id);
    }
    for (auto& flash : trackFlash) flash = 0.0f;
}

float HidamariProcessor::rawValue (const char* id) const
{
    return rawValues[static_cast<size_t> (hdm::paramIndexOf (id))]->load (std::memory_order_relaxed);
}

int HidamariProcessor::getRhythmIndex() const { return juce::jlimit (0, hdm::kNumRhythms - 1, juce::roundToInt (rawValue ("rhythm"))); }
int HidamariProcessor::getVariation() const   { return juce::jlimit (0, 1, juce::roundToInt (rawValue ("variation"))); }

hdm::Pattern HidamariProcessor::getCurrentPattern() const { return hdm::toPattern (hdm::getRhythm (getRhythmIndex()), getVariation()); }
int HidamariProcessor::getPatternLength() const           { return hdm::getRhythm (getRhythmIndex()).length; }
int HidamariProcessor::getStepsPerBeat() const            { return hdm::getRhythm (getRhythmIndex()).perBeat; }

void HidamariProcessor::updateEngineParams()
{
    hdm::Params p;
    for (int i = 0; i < hdm::kNumParams; ++i)
        p.*(hdm::kParams[i].field) = rawValues[static_cast<size_t> (i)]->load (std::memory_order_relaxed);
    engine.setParams (p);
}

void HidamariProcessor::pushPatternToEngine()
{
    const int rhythm = getRhythmIndex(), variation = getVariation();
    const int key = rhythm * 2 + variation;
    if (key != shownRhythmKey)
    {
        shownRhythmKey = key;
        const auto& r = hdm::getRhythm (rhythm);
        engine.setPattern (hdm::toPattern (r, variation), r.perBeat, r.length);
    }
    engine.setMuteMask (muteMask.load (std::memory_order_relaxed));
}

void HidamariProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    pendingOffCount = 0;
    shownRhythmKey = -1;
    engine.prepare (sampleRate);
    updateEngineParams();
    pushPatternToEngine();
    engine.snapToParams();
}

void HidamariProcessor::reset() { engine.allSoundOff(); }

bool HidamariProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void HidamariProcessor::handleNoteOn (int note, float velocity)
{
    // MIDI LEARN 中にパッド(トラック)が選ばれていれば、このノートを覚える
    const int target = learnTarget.load();
    if (target >= kLearnPadBase)
    {
        learnTarget = -1;
        midiMap->assignNote (note, target - kLearnPadBase);
    }

    const int track = midiMap->trackFor (note);
    if (track >= 0) engine.trigger (track, velocity);
}

void HidamariProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                     handleNoteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isAllSoundOff())           engine.allSoundOff();
    else if (m.isController())            handleMappedController (m.getControllerNumber(), m.getControllerValue());
}

bool HidamariProcessor::handleMappedController (int cc, int value)
{
    if (! MidiMap::canAssign (cc)) return false;

    const int target = learnTarget.load();
    if (target >= 0 && target < kLearnPadBase)
    {
        learnTarget = -1;
        midiMap->assign (cc, target);
    }

    const int param = midiMap->paramFor (cc);
    if (param < 0) return false;

    parameters[static_cast<size_t> (param)]->setValueNotifyingHost (static_cast<float> (value) / 127.0f);
    updateEngineParams(); // このブロックの残りの音にすぐ反映する
    return true;
}

void HidamariProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) { buffer.clear(); return; }

    updateEngineParams();
    pushPatternToEngine();
    updateTransport();

    // 画面のパッドが押されていたら鳴らす
    const int pressed = uiTriggers.exchange (0);
    for (int t = 0; t < hdm::kNumTracks; ++t)
        if ((pressed >> t) & 1) engine.trigger (t, 0.9f);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    engine.beginBlock();

    // MIDI が届いた位置でぴったり区切って音を作る
    int done = 0;
    for (const auto metadata : midi)
    {
        const int at = juce::jlimit (done, total, metadata.samplePosition);
        if (at > done) { engine.render (left + done, right + done, at - done); done = at; }
        handleMidi (metadata.getMessage());
    }
    if (total > done) engine.render (left + done, right + done, total - done);

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, total);

    // 受け取った MIDI は音を鳴らしたら捨て、代わりに内蔵リズムの音を MIDI として送り出す(ノリのずれも含む)
    midi.clear();
    {
        const int offLength = juce::jmax (1, static_cast<int> (currentSampleRate * 0.08));
        for (int i = 0; i < engine.getSeqEventCount(); ++i)
        {
            const auto& e = engine.getSeqEvent (i);
            const int note = midiMap->noteFor (e.track);
            if (note < 0) continue;
            const int at = juce::jlimit (0, total - 1, e.sample);
            midi.addEvent (juce::MidiMessage::noteOn (10, note, e.velocity), at);
            if (pendingOffCount < static_cast<int> (pendingOffs.size()))
                pendingOffs[static_cast<size_t> (pendingOffCount++)] = { note, at + offLength };
        }
        for (int i = 0; i < pendingOffCount;)
        {
            auto& off = pendingOffs[static_cast<size_t> (i)];
            if (off.remaining < total)
            {
                midi.addEvent (juce::MidiMessage::noteOff (10, off.note), juce::jmax (0, off.remaining));
                off = pendingOffs[static_cast<size_t> (--pendingOffCount)];
            }
            else { off.remaining -= total; ++i; }
        }
    }

    outputLevel.store (buffer.getMagnitude (0, total), std::memory_order_relaxed);
    shownStep.store (engine.getCurrentStep(), std::memory_order_relaxed);
    for (int t = 0; t < hdm::kNumTracks; ++t) trackFlash[static_cast<size_t> (t)].store (engine.getFlash (t), std::memory_order_relaxed);
}

void HidamariProcessor::updateTransport()
{
    double bpm = 0.0, position = 0.0;
    bool playing = false;

    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            if (const auto hostBpm = info->getBpm()) bpm = *hostBpm;
            if (const auto ppq = info->getPpqPosition())
            {
                position = *ppq;
                playing = info->getIsPlaying();
            }
        }

    hostTempo.store (bpm, std::memory_order_relaxed);
    hostPlaying.store (playing, std::memory_order_relaxed);
    engine.setTransport (bpm, playing, position);
}

void HidamariProcessor::setMuted (int track, bool shouldMute)
{
    const int bit = 1 << track;
    if (shouldMute) muteMask.fetch_or (bit);
    else            muteMask.fetch_and (~bit);
}

void HidamariProcessor::loadKit (int index)
{
    if (index < 0 || index >= hdm::kNumKits) return;
    currentKit = index;
    const auto kitParams = hdm::getKitParams (index);

    // 音色の項目だけを書き換える(音量のスライダー・演奏用の設定・リズムは残す)
    for (int i = 0; i < hdm::kNumKitParams; ++i)
    {
        const auto& info = hdm::kParams[i];
        if (juce::String (info.id).endsWith ("Level")) continue;
        if (auto* parameter = state.getParameter (info.id))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (kitParams.*info.field));
            parameter->endChangeGesture();
        }
    }

    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void HidamariProcessor::loadRhythm (int index)
{
    if (index < 0 || index >= hdm::kNumRhythms) return;
    const auto& r = hdm::getRhythm (index);

    for (const auto& [id, value] : { std::pair<const char*, float> { "rhythm", static_cast<float> (index) }, { "tempo", r.tempo } })
        if (auto* parameter = state.getParameter (id))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
            parameter->endChangeGesture();
        }
}

void HidamariProcessor::setCurrentProgram (int index)
{
    // DAW がプロジェクトを開いた直後に同じ番号を指定してきても、保存した値を上書きしない
    if (index != currentKit.load()) loadKit (index);
}

const juce::String HidamariProcessor::getProgramName (int index)
{
    if (index < 0 || index >= hdm::kNumKits) return {};
    return utf8 (hdm::getKit (index).name);
}

void HidamariProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto tree = state.copyState();
    tree.setProperty ("kit", currentKit.load(), nullptr);
    tree.setProperty ("mute", muteMask.load(), nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary (*xml, destination);
}

void HidamariProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            currentKit = juce::jlimit (0, hdm::kNumKits - 1, static_cast<int> (tree.getProperty ("kit", 0)));
            muteMask = static_cast<int> (tree.getProperty ("mute", 0)) & ((1 << hdm::kNumTracks) - 1);
            state.replaceState (tree);
        }
}

juce::AudioProcessorEditor* HidamariProcessor::createEditor() { return new HidamariEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HidamariProcessor(); }

// ───────────── リズムを MIDI ファイルにする ─────────────
juce::File HidamariProcessor::exportPatternMidi (const juce::File& folder) const
{
    constexpr int ticksPerQuarter = 480;
    const auto& rhythm = hdm::getRhythm (getRhythmIndex());
    const auto pattern = getCurrentPattern();
    const int ticksPerStep = ticksPerQuarter / rhythm.perBeat;
    const float swing = rawValue ("swing");
    const float tempo = rawValue ("tempo");
    const int feel = juce::jlimit (0, hdm::kNumFeels - 1, juce::roundToInt (rawValue ("feel")));
    const float depth = juce::jlimit (0.0f, 1.0f, rawValue ("depth"));

    juce::MidiMessageSequence track;
    track.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jmax (30.0f, tempo))), 0.0);
    track.addEvent (juce::MidiMessage::timeSignatureMetaEvent (rhythm.length / rhythm.perBeat, 4), 0.0);

    for (int t = 0; t < hdm::kNumTracks; ++t)
    {
        const int note = const_cast<HidamariProcessor*> (this)->midiMap->noteFor (t);
        if (note < 0) continue;
        for (int s = 0; s < rhythm.length; ++s)
        {
            const int level = pattern[static_cast<size_t> (t)][static_cast<size_t> (s)];
            if (level <= 0) continue;
            // 裏拍は SWING の分だけ後ろへ、さらに FEEL のずれ(エンジンと同じ)。小節の頭より前にはならない
            double start = s * ticksPerStep + ((s & 1) ? static_cast<double> (swing) / 3.0 * ticksPerStep : 0.0)
                           + static_cast<double> (hdm::feelOffsetBeats (feel, t, depth)) * ticksPerQuarter;
            start = juce::jmax (0.0, start);
            const auto velocity = static_cast<juce::uint8> (juce::jlimit (1, 127, juce::roundToInt (hdm::kStepVelocity[level] * 127.0f)));
            track.addEvent (juce::MidiMessage::noteOn (10, note, velocity), start);
            track.addEvent (juce::MidiMessage::noteOff (10, note), start + ticksPerStep * 0.5);
        }
    }
    track.addEvent (juce::MidiMessage::endOfTrack(), rhythm.length * ticksPerStep);
    track.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ticksPerQuarter);
    file.addTrack (track);

    const auto name = juce::File::createLegalFileName (juce::String ("Hidamari ") + rhythm.name + (getVariation() > 0 ? " B " : " A ") + hdm::kFeelNames[feel]);
    folder.createDirectory();
    const auto target = folder.getChildFile (name + ".mid");
    juce::TemporaryFile temp (target);
    if (auto stream = temp.getFile().createOutputStream())
    {
        file.writeTo (*stream);
        stream.reset();
        if (temp.overwriteTargetFileWithTemporary()) return target;
    }
    return {};
}
