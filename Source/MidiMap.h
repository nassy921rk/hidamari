// MIDI LEARN の割り当て表
//   ・CC(ノブやフェーダー) → つまみ
//   ・ノート(パッド・鍵盤)  → ドラムの種類(kick, snare ...)
//
// ・割り当てはキーボード側の設定なので、曲ごとではなくパソコンに1つ保存します。
//   Windows の保存先: %APPDATA%\BedroomLab\Hidamari\midi-map.xml
// ・同じ DAW で複数の hidamari を開いた場合も、この表を共有します。
#pragma once
#include <array>
#include <atomic>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Params.h"

// MIDI LEARN の対象を表す番号: 0〜(つまみの数-1) はつまみ、kLearnPadBase + トラック番号 はパッド
inline constexpr int kLearnPadBase = 1000;

class MidiMap final : private juce::AsyncUpdater
{
public:
    MidiMap()
    {
        for (auto& slot : ccToParam) slot = -1;
        setDefaultNotes();
        load();
    }

    ~MidiMap() override
    {
        cancelPendingUpdate();
        saveIfChanged();
    }

    // ── CC → つまみ ──
    // サステインペダル(64)と、全消音などの特別な番号(120以上)は割り当てない
    static bool canAssign (int cc) { return cc >= 0 && cc < 120 && cc != 64; }

    int paramFor (int cc) const { return cc >= 0 && cc < 128 ? ccToParam[static_cast<size_t> (cc)].load() : -1; }

    int ccFor (int param) const
    {
        for (int cc = 0; cc < 128; ++cc)
            if (ccToParam[static_cast<size_t> (cc)].load() == param) return cc;
        return -1;
    }

    // 1つの CC と1つのつまみが対になるように割り当てる(音の処理中にも呼ばれる)
    void assign (int cc, int param)
    {
        if (! canAssign (cc) || param < 0 || param >= hdm::kNumParams) return;
        removeParam (param);
        ccToParam[static_cast<size_t> (cc)] = param;
        markChanged();
    }

    void remove (int param) { removeParam (param); markChanged(); }

    // ── ノート → ドラム ──
    // 初期値は GM ドラム配置(MPC などのパッドの初期設定と同じ並び)
    int trackFor (int note) const { return note >= 0 && note < 128 ? noteToTrack[static_cast<size_t> (note)].load() : -1; }

    // このドラムを鳴らすノート(画面に出す代表の1つ)。初期の代表は GM の標準(キック=36 など)。なければ -1
    int noteFor (int track) const
    {
        static constexpr int primary[hdm::kNumTracks] = { 36, 38, 42, 46, 75, 70, 63, 56 };
        if (track >= 0 && track < hdm::kNumTracks && noteToTrack[static_cast<size_t> (primary[track])].load() == track)
            return primary[track];
        for (int n = 0; n < 128; ++n)
            if (noteToTrack[static_cast<size_t> (n)].load() == track) return n;
        return -1;
    }

    // 1つのドラムは1つのノートに割り当て直す(古い対応は消える)
    void assignNote (int note, int track)
    {
        if (note < 0 || note >= 128 || track < 0 || track >= hdm::kNumTracks) return;
        for (auto& slot : noteToTrack)
        {
            int expected = track;
            slot.compare_exchange_strong (expected, -1);
        }
        noteToTrack[static_cast<size_t> (note)] = track;
        notesCustomized = true;
        markChanged();
    }

    void removeNote (int track)
    {
        for (auto& slot : noteToTrack)
        {
            int expected = track;
            slot.compare_exchange_strong (expected, -1);
        }
        notesCustomized = true;
        markChanged();
    }

    // CC もノートも、初期の状態に戻す
    void clear()
    {
        for (auto& slot : ccToParam) slot = -1;
        setDefaultNotes();
        notesCustomized = false;
        markChanged();
    }

    // 画面の描き直しが必要かを調べるための番号
    int getVersion() const { return version.load(); }

    static juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 3); }

private:
    static juce::File getFile()
    {
        auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        folder = folder.getChildFile ("Application Support");
       #endif
        return folder.getChildFile ("BedroomLab").getChildFile ("Hidamari").getChildFile ("midi-map.xml");
    }

    void setDefaultNotes()
    {
        for (auto& slot : noteToTrack) slot = -1;
        // GM ドラムの並びに近い割り当て(claves=75, maracas=70, conga=62〜64, cowbell=56)
        const struct { int note, track; } defaults[] =
        {
            { 35, hdm::kKick }, { 36, hdm::kKick },
            { 38, hdm::kSnare }, { 40, hdm::kSnare },
            { 42, hdm::kHat }, { 44, hdm::kHat },
            { 46, hdm::kCymbal }, { 49, hdm::kCymbal }, { 51, hdm::kCymbal }, { 57, hdm::kCymbal },
            { 75, hdm::kClaves }, { 37, hdm::kClaves },
            { 69, hdm::kMaracas }, { 70, hdm::kMaracas },
            { 62, hdm::kConga }, { 63, hdm::kConga }, { 64, hdm::kConga },
            { 56, hdm::kBell }, { 53, hdm::kBell },
        };
        for (const auto& d : defaults) noteToTrack[static_cast<size_t> (d.note)] = d.track;
    }

    void removeParam (int param)
    {
        for (auto& slot : ccToParam)
        {
            int expected = param;
            slot.compare_exchange_strong (expected, -1);
        }
    }

    void markChanged()
    {
        ++version;
        unsaved = true;
        triggerAsyncUpdate(); // ファイルへの保存は、音の処理の外で行う
    }

    void handleAsyncUpdate() override { saveIfChanged(); }

    void saveIfChanged()
    {
        if (! unsaved.exchange (false)) return;

        juce::XmlElement xml ("HIDAMARI_MIDI_MAP");
        for (int cc = 0; cc < 128; ++cc)
        {
            const int param = ccToParam[static_cast<size_t> (cc)].load();
            if (param < 0) continue;
            auto* entry = xml.createNewChildElement ("MAP");
            entry->setAttribute ("cc", cc);
            entry->setAttribute ("param", hdm::kParams[param].id);
        }

        if (notesCustomized)
        {
            for (int note = 0; note < 128; ++note)
            {
                const int track = noteToTrack[static_cast<size_t> (note)].load();
                if (track < 0) continue;
                auto* entry = xml.createNewChildElement ("PAD");
                entry->setAttribute ("note", note);
                entry->setAttribute ("track", track);
            }
            xml.setAttribute ("notes", "custom");
        }

        const auto file = getFile();
        if (file.getParentDirectory().createDirectory().wasOk())
            xml.writeTo (file);
    }

    void load()
    {
        const auto xml = juce::parseXML (getFile());
        if (xml == nullptr || ! xml->hasTagName ("HIDAMARI_MIDI_MAP")) return;

        for (auto* entry : xml->getChildIterator())
        {
            if (entry->hasTagName ("MAP"))
            {
                const int cc = entry->getIntAttribute ("cc", -1);
                const auto id = entry->getStringAttribute ("param");
                for (int i = 0; i < hdm::kNumParams; ++i)
                    if (id == hdm::kParams[i].id && canAssign (cc))
                        ccToParam[static_cast<size_t> (cc)] = i;
            }
        }

        if (xml->getStringAttribute ("notes") == "custom")
        {
            for (auto& slot : noteToTrack) slot = -1;
            notesCustomized = true;
            for (auto* entry : xml->getChildWithTagNameIterator ("PAD"))
            {
                const int note = entry->getIntAttribute ("note", -1);
                const int track = entry->getIntAttribute ("track", -1);
                if (note >= 0 && note < 128 && track >= 0 && track < hdm::kNumTracks)
                    noteToTrack[static_cast<size_t> (note)] = track;
            }
        }
    }

    std::array<std::atomic<int>, 128> ccToParam;
    std::array<std::atomic<int>, 128> noteToTrack;
    std::atomic<int> version { 0 };
    std::atomic<bool> unsaved { false };
    std::atomic<bool> notesCustomized { false };
};
