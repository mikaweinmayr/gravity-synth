cmake_minimum_required(VERSION 3.22)

project(Gravity VERSION 0.2.0)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

# JUCE is downloaded when you configure the project; it is not part of this repository.
# To use a local JUCE checkout instead: -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(GRAVITY_FORMATS AU VST3 Standalone)
elseif(UNIX)
    set(GRAVITY_FORMATS VST3 LV2 Standalone)
else()
    set(GRAVITY_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Gravity
    COMPANY_NAME "MW"
    PRODUCT_NAME "Gravity"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Mwsy
    PLUGIN_CODE Grv1
    LV2URI "https://github.com/mikaweinmayr/gravity-synth"
    FORMATS ${GRAVITY_FORMATS})

target_sources(Gravity
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/GravityEngine.cpp
        Source/Parameters.cpp
        Source/UI/Theme.cpp
        Source/UI/Controls.cpp
        Source/UI/OrbitView.cpp)

# Fonts (SIL Open Font License, see Resources/Fonts/OFL-*.txt)
juce_add_binary_data(GravityFonts
    SOURCES
        Resources/Fonts/SpaceGrotesk-Regular.ttf
        Resources/Fonts/SpaceGrotesk-Medium.ttf
        Resources/Fonts/SpaceGrotesk-Bold.ttf
        Resources/Fonts/JetBrainsMono-Regular.ttf)

target_compile_features(Gravity PRIVATE cxx_std_17)

target_compile_definitions(Gravity
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        # Audio codecs are not needed; leaving them out keeps third-party code (and notices) minimal.
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0)

target_link_libraries(Gravity
    PRIVATE
        GravityFonts
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional developer tools: cmake -B build -DGRAVITY_BUILD_TESTS=ON
option(GRAVITY_BUILD_TESTS "Build the engine render test and the UI snapshot tool" OFF)

if(GRAVITY_BUILD_TESTS)
    # the plugin target also defines JUCE_STANDALONE_APPLICATION; silence that on clang
    set(GRAVITY_TEST_FLAGS $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-macro-redefined>)

    # Engine tests + demo renders: ./build/RenderTest_artefacts/Release/RenderTest
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    target_sources(RenderTest PRIVATE Tests/RenderTest.cpp)
    target_compile_features(RenderTest PRIVATE cxx_std_17)
    target_compile_definitions(RenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_compile_options(RenderTest PRIVATE ${GRAVITY_TEST_FLAGS})
    target_link_libraries(RenderTest PRIVATE Gravity juce::juce_audio_formats juce::juce_recommended_config_flags)

    # Editor screenshot with a chord held: ./build/UISnapshot_artefacts/Release/UISnapshot
    juce_add_console_app(UISnapshot PRODUCT_NAME "UISnapshot")
    target_sources(UISnapshot PRIVATE Tests/UISnapshot.cpp)
    target_compile_features(UISnapshot PRIVATE cxx_std_17)
    target_compile_definitions(UISnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_compile_options(UISnapshot PRIVATE ${GRAVITY_TEST_FLAGS})
    target_link_libraries(UISnapshot PRIVATE Gravity juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
