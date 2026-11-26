# JUCE plugin: AU (macOS), VST3, Standalone.
#
# JUCE is fetched from GitHub unless RD_JUCE_DIR points to a local checkout.
include(FetchContent)

set(RD_JUCE_DIR "" CACHE PATH "Local JUCE checkout (optional, otherwise fetched)")
if(RD_JUCE_DIR)
    add_subdirectory("${RD_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

if(APPLE)
    set(RD_FORMATS AU VST3 Standalone)
    option(RD_INSTALL_PLUGINS "Copy AU/VST3 into ~/Library/Audio/Plug-Ins after building" ON)
else()
    # Zynthian / Linux: Standalone for VNC UI; VST3 optional (heavy). LV2 UI via JUCE later.
    option(RD_BUILD_VST3 "Build VST3 on non-Apple platforms" OFF)
    option(RD_BUILD_JUCE_LV2 "Build JUCE LV2 (with editor UI) on Linux" OFF)
    set(RD_FORMATS Standalone)
    if(RD_BUILD_VST3)
        list(APPEND RD_FORMATS VST3)
    endif()
    if(RD_BUILD_JUCE_LV2)
        list(APPEND RD_FORMATS LV2)
    endif()
    option(RD_INSTALL_PLUGINS "Copy the VST3 into the user plug-in folder after building" OFF)
endif()

juce_add_plugin(RubberDuckRevival
    PRODUCT_NAME "RubDuck"
    COMPANY_NAME "RubDuck"
    BUNDLE_ID com.samkieffer.rubduck
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/AppIcon.png"  # from AppIcon.svg
    PLUGIN_MANUFACTURER_CODE Rdrv
    PLUGIN_CODE Rdh3
    FORMATS ${RD_FORMATS}
    LV2URI "https://github.com/00GhostRadio/rubberduck-revival-lv2#rubduck"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${RD_INSTALL_PLUGINS}
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    DESCRIPTION "Re-creation of d-lusion's Rubber Duck H3O+ bassline machine")

target_sources(RubberDuckRevival PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/StepEditor.cpp
    Source/KeyLayout.cpp
    Source/MidiExport.cpp
    Source/Theme.cpp
    Source/RdLookAndFeel.cpp
    Source/StandaloneApp.cpp
    Source/Widgets.cpp)

# Interface fonts (SIL Open Font License, see Fonts/OFL-*.txt).
juce_add_binary_data(RubberDuckFonts
    HEADER_NAME RdFonts.h
    NAMESPACE RdFonts
    SOURCES
        Fonts/BarlowCondensed-Medium.ttf
        Fonts/BarlowCondensed-SemiBold.ttf
        Fonts/BarlowCondensed-Bold.ttf
        Fonts/ShareTechMono-Regular.ttf
        Fonts/IBMPlexMono-Medium.ttf
        Fonts/IBMPlexMono-Bold.ttf)

target_compile_definitions(RubberDuckRevival PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
if(UNIX AND NOT APPLE)
    # Zynthian / Linux: register as a JACK client (default JUCE_JACK=0).
    target_compile_definitions(RubberDuckRevival PUBLIC JUCE_JACK=1)
endif()

target_link_libraries(RubberDuckRevival
    PRIVATE
        rdcore
        RubberDuckFonts
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
if(APPLE)
    # Keyboard layout lookup for the tracker-style note entry (KeyLayout.cpp).
    target_link_libraries(RubberDuckRevival PRIVATE "-framework Carbon")
endif()

# Zynthian pages: JUCE writes ungrouped parameters. Tag them after the TTL exists.
if(TARGET RubberDuckRevival_LV2)
    add_custom_command(TARGET RubberDuckRevival_LV2 POST_BUILD
        COMMAND python3 "${CMAKE_SOURCE_DIR}/lv2/organize_zynthian_params.py"
                "${CMAKE_CURRENT_BINARY_DIR}/RubberDuckRevival_artefacts/${CMAKE_BUILD_TYPE}/LV2/RubDuck.lv2/dsp.ttl"
        VERBATIM)
endif()

# Headless processor tests (simulated host transport).
juce_add_console_app(RubberDuckPluginTests PRODUCT_NAME "RubberDuckPluginTests")
target_sources(RubberDuckPluginTests PRIVATE ${CMAKE_SOURCE_DIR}/tests/PluginTests.cpp)
# Modal loops: the editor tests pump the message loop so the editor's timers run.
target_compile_definitions(RubberDuckPluginTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(RubberDuckPluginTests PRIVATE RubberDuckRevival rdcore juce::juce_audio_processors
    juce::juce_recommended_config_flags)
if(RD_BUILD_TOOLS AND EXISTS "${RD_CONTENT_DIR}/Acid_was_my_first_love.h30")
    add_test(NAME plugin_processor COMMAND RubberDuckPluginTests "${RD_CONTENT_DIR}")
endif()
