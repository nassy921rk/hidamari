cmake_minimum_required(VERSION 3.22)

project(Hidamari VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ───────── JUCE を取得する(公開リポジトリ juce-framework/JUCE の 9.0.5) ─────────
# すでに手元に JUCE があるときは、cmake に -DFETCHCONTENT_SOURCE_DIR_JUCE=<JUCE のフォルダー> を付けると
# ダウンロードを省けます。
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.5
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ───────── プラグイン本体 ─────────
# COMPANY_NAME と、2つの4文字コードが、DAW から見た「名前と ID」です(使い始めたあとに変えると、別のプラグインと認識されます)。
#   PLUGIN_MANUFACTURER_CODE: 作者を表す4文字(先頭は大文字。ほかのプラグインと同じ Blab)
#   PLUGIN_CODE:              このプラグインを表す4文字(hazebox の Hzbx、ほかの Yrua / Bota / Frea / Myri / Uroa / Mdrm とは別)
#   ※ Hdmr は Claude が決めた仮の名前・コードです
juce_add_plugin(Hidamari
    COMPANY_NAME               "BedroomLab"
    PRODUCT_NAME               "Hidamari"
    PLUGIN_MANUFACTURER_CODE   Blab
    PLUGIN_CODE                Hdmr
    FORMATS                    VST3 Standalone
    IS_SYNTH                   TRUE
    NEEDS_MIDI_INPUT           TRUE
    NEEDS_MIDI_OUTPUT          TRUE
    IS_MIDI_EFFECT             FALSE
    VST3_CATEGORIES            Instrument Drum
    COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(Hidamari PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/MidiMap.h
    Source/Params.h
    Source/Presets.h
    Source/dsp/Common.h
    Source/dsp/Drums.h
    Source/dsp/Effects.h
    Source/dsp/Engine.h)

target_compile_definitions(Hidamari PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# Linux で X11 の拡張部品や ALSA の開発用ファイルが入っていない環境で試すためのスイッチ(Windows では使いません)
if(HIDAMARI_LINUX_MINIMAL)
    target_compile_definitions(Hidamari PUBLIC
        JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XINPUT=0)
endif()

target_link_libraries(Hidamari
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ソースは UTF-8 で書いてあります(Windows の Visual Studio に伝える)
target_compile_options(Hidamari PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# ───────── 音の部分の自動テスト(JUCE なし。任意) ─────────
option(HIDAMARI_BUILD_TESTS "Build the sound self-test" ON)
if(HIDAMARI_BUILD_TESTS)
    add_executable(HidamariSoundTest tests/render.cpp)
    target_compile_options(HidamariSoundTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
endif()
