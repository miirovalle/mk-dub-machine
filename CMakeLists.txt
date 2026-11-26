cmake_minimum_required(VERSION 3.22)

project(MKDubMachine VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "macOS deployment target")
endif()

# iPadOS floor. Must not be passed as CMAKE_OSX_DEPLOYMENT_TARGET on an iOS
# build: that variable also feeds juceaide, which is a macOS host tool.
set(CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "17.0" CACHE STRING "iPadOS deployment target")

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(MK_BUILD_PLUGIN   "Build the VST3 / AUv3 / Standalone targets" ON)
option(MK_BUILD_TESTS    "Build the portable DSP test suite" ON)
option(MK_BUILD_RENDERER "Build the offline preset renderer" ON)
option(MK_INSTALL_PLUGINS "Copy built plug-ins into the system plug-in folder" OFF)

set(MK_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (defaults to ../JUCE)")
set(MK_JUCE_VERSION "9.0.5" CACHE STRING "JUCE version to fetch when no local checkout exists")

# ---------------------------------------------------------------------------
# Portable DSP core: no JUCE, no host, fully testable.
# ---------------------------------------------------------------------------
set(MKDUB_CORE_SOURCES
    Source/DSP/Params.cpp
    Source/DSP/Wavetable.cpp
    Source/DSP/Voice.cpp
    Source/DSP/SynthEngine.cpp
    Source/DSP/DubEngine.cpp
    Source/DSP/Presets.cpp
    Source/DSP/Effects/EchoEngine.cpp
    Source/DSP/Effects/ReverbEngine.cpp
    Source/DSP/Effects/ModFx.cpp
    Source/DSP/Effects/ColourStages.cpp
)

add_library(mkdub_core STATIC ${MKDUB_CORE_SOURCES})
target_include_directories(mkdub_core PUBLIC Source)
target_compile_features(mkdub_core PUBLIC cxx_std_17)

if (MSVC)
    target_compile_options(mkdub_core PRIVATE /W3 /permissive- /fp:precise)
    target_compile_definitions(mkdub_core PRIVATE _USE_MATH_DEFINES NOMINMAX)
else()
    target_compile_options(mkdub_core PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# Aggressive release optimisation for iPad / iPhone (A10X: 3 cores, 4 GB).
# -fno-math-errno matters most: it lets exp2/tan become plain instructions.
if (APPLE AND NOT MSVC)
    target_compile_options(mkdub_core PRIVATE
        $<$<CONFIG:Release>:-O3>
        $<$<CONFIG:Release>:-fno-math-errno>
        $<$<CONFIG:Release>:-fno-trapping-math>
        $<$<CONFIG:Release>:-fomit-frame-pointer>
        $<$<CONFIG:Release>:-fvisibility=hidden>
        $<$<CONFIG:Release>:-fvisibility-inlines-hidden>
    )
endif()

if (CMAKE_SYSTEM_NAME STREQUAL "iOS" OR IOS)
    set(MK_TARGET_IOS TRUE)
else()
    set(MK_TARGET_IOS FALSE)
endif()

# ---------------------------------------------------------------------------
# Tests and offline renderer
# ---------------------------------------------------------------------------
if (MK_BUILD_TESTS AND NOT MK_TARGET_IOS)
    add_executable(mkdub_tests
        Tests/TestMain.cpp
        Tests/TestEngine.cpp
        Tests/TestEffects.cpp
        Tests/TestPresets.cpp
    )
    target_link_libraries(mkdub_tests PRIVATE mkdub_core)
    target_include_directories(mkdub_tests PRIVATE Tests)

    if (MSVC)
        target_compile_options(mkdub_tests PRIVATE /W3 /permissive-)
    endif()

    enable_testing()
    add_test(NAME mkdub_tests COMMAND mkdub_tests)
endif()

if (MK_BUILD_RENDERER AND NOT MK_TARGET_IOS)
    add_executable(mkdub_render Tools/RenderPresets.cpp)
    target_link_libraries(mkdub_render PRIVATE mkdub_core)

    add_executable(mkdub_bench Tools/Benchmark.cpp)
    target_link_libraries(mkdub_bench PRIVATE mkdub_core)
endif()

# ---------------------------------------------------------------------------
# PLUGIN (JUCE)
# ---------------------------------------------------------------------------
if (MK_BUILD_PLUGIN)
    if (MK_JUCE_PATH STREQUAL "")
        get_filename_component(_default_juce "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" ABSOLUTE)

        if (EXISTS "${_default_juce}/CMakeLists.txt")
            set(MK_JUCE_PATH "${_default_juce}")
        endif()
    endif()

    if (MK_JUCE_PATH STREQUAL "")
        include(FetchContent)
        FetchContent_Declare(JUCE
            URL "https://github.com/juce-framework/JUCE/archive/refs/tags/${MK_JUCE_VERSION}.zip"
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        FetchContent_MakeAvailable(JUCE)
    else()
        message(STATUS "Using local JUCE at ${MK_JUCE_PATH}")
        add_subdirectory("${MK_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
    endif()

    if (MK_TARGET_IOS)
        set(plugin_formats AUv3 Standalone)
    elseif (APPLE)
        set(plugin_formats VST3 AU AUv3 Standalone)
    else()
        set(plugin_formats VST3 Standalone)
    endif()

    juce_add_plugin(MKDubMachine
        COMPANY_NAME "MK"
        BUNDLE_ID "com.mk.dubmachine"
        PLUGIN_MANUFACTURER_CODE Mkdm
        PLUGIN_CODE Mkds
        FORMATS ${plugin_formats}
        PRODUCT_NAME "MK Dub Machine"
        DESCRIPTION "Dub synthesizer and Jamaican dub effects workstation"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD ${MK_INSTALL_PLUGINS}
        VST3_CATEGORIES Instrument Synth
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icon-1024.png"
        HARDENED_RUNTIME_ENABLED TRUE
        MICROPHONE_PERMISSION_ENABLED FALSE
        TARGETED_DEVICE_FAMILY "2"
        IPAD_SCREEN_ORIENTATIONS UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight
                     UIInterfaceOrientationPortrait UIInterfaceOrientationPortraitUpsideDown)

    target_sources(MKDubMachine PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginProcessor.h
        Source/Plugin/PluginEditor.cpp
        Source/Plugin/PluginEditor.h
        Source/UI/Theme.cpp
        Source/UI/Widgets.cpp
        Source/UI/Displays.cpp
        Source/UI/Pages.cpp)

    target_include_directories(MKDubMachine PRIVATE Source)

    target_compile_definitions(MKDubMachine PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)

    target_link_libraries(MKDubMachine
        PRIVATE
            mkdub_core
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    if (MK_TARGET_IOS)
        # Ship one slice: every iPad that runs iPadOS 17 is arm64.
        foreach (target MKDubMachine MKDubMachine_Standalone MKDubMachine_AUv3)
            if (TARGET ${target})
                set_target_properties(${target} PROPERTIES
                    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "2"
                    XCODE_ATTRIBUTE_SUPPORTS_MACCATALYST "NO"
                    XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "17.0"
                    XCODE_ATTRIBUTE_ARCHS "arm64"
                    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "NO"
                    XCODE_ATTRIBUTE_VALID_ARCHS "arm64"
                    XCODE_ATTRIBUTE_ENABLE_TESTABILITY "NO"
                    XCODE_ATTRIBUTE_DEAD_CODE_STRIPPING "YES"
                    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"
                    XCODE_ATTRIBUTE_GCC_SYMBOLS_PRIVATE_EXTERN "YES"
                    XCODE_ATTRIBUTE_CLANG_LTO "YES"
                )
            endif()
        endforeach()
    endif()

    # Headless wrapper test: drives the real AudioProcessor through prepare,
    # MIDI, processBlock, state save/restore and preset loading.
    if (NOT MK_TARGET_IOS)
        juce_add_console_app(MKDubMachineSmoke PRODUCT_NAME "MK Dub Machine Smoke Test")
        target_sources(MKDubMachineSmoke PRIVATE
            Tools/PluginSmokeTest.cpp
            Source/Plugin/PluginProcessor.cpp
            Source/Plugin/PluginEditor.cpp
            Source/UI/Theme.cpp
            Source/UI/Widgets.cpp
            Source/UI/Displays.cpp
            Source/UI/Pages.cpp)
        target_include_directories(MKDubMachineSmoke PRIVATE Source)
        target_compile_definitions(MKDubMachineSmoke PRIVATE
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_STANDALONE_APPLICATION=0)
        target_link_libraries(MKDubMachineSmoke
            PRIVATE
                mkdub_core
                juce::juce_audio_utils
                juce::juce_dsp
                juce::juce_gui_extra
            PUBLIC
                juce::juce_recommended_config_flags)

        add_test(NAME MKDubMachineSmoke COMMAND MKDubMachineSmoke)
    endif()
endif()
