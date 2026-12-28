cmake_minimum_required (VERSION 3.22)
set (CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project (Solder VERSION 1.0.0 LANGUAGES C CXX)
if (APPLE)
    enable_language (OBJC OBJCXX)
endif()
set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set (CMAKE_BUILD_TYPE Release)
endif()
option (SOLDER_BUILD_TESTS "Build the command-line test tools" ON)
option (SOLDER_COPY_PLUGINS "Install the plugins into the user plugin folders after building" OFF)

# JUCE: point SOLDER_JUCE_PATH at an existing checkout, otherwise it is downloaded.
set (SOLDER_JUCE_PATH "" CACHE PATH "Existing JUCE checkout")
if (SOLDER_JUCE_PATH)
    add_subdirectory ("${SOLDER_JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable (JUCE)
endif()

# The simulation core has no dependency on JUCE.
add_library (solder_core STATIC core/Models.cpp core/Schematic.cpp core/Circuit.cpp core/Spice.cpp)
target_include_directories (solder_core PUBLIC core)
set_target_properties (solder_core PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if (NOT MSVC)
    target_compile_options (solder_core PRIVATE $<IF:$<CONFIG:Debug>,-O1,-O3> -Wall -Wextra -fno-math-errno)
endif()

file (GLOB SOLDER_ASSETS CONFIGURE_DEPENDS presets/*.solder assets/*.ttf assets/*.flac)
juce_add_binary_data (solder_assets SOURCES ${SOLDER_ASSETS})
set_target_properties (solder_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set (SOLDER_PLUGIN_SOURCES plugin/Engine.cpp plugin/Cabinet.cpp plugin/PluginProcessor.cpp plugin/PluginEditor.cpp plugin/SchematicView.cpp plugin/Panels.cpp plugin/WaveScope.cpp)
set (SOLDER_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_MODAL_LOOPS_PERMITTED=0 SOLDER_VERSION="${PROJECT_VERSION}")

set (SOLDER_FORMATS VST3)
if (APPLE)
    list (APPEND SOLDER_FORMATS AU)
endif()
juce_add_plugin (SolderPlugin
    PRODUCT_NAME "Solder" COMPANY_NAME "Solder" BUNDLE_ID "app.solder.plugin"
    PLUGIN_MANUFACTURER_CODE Sldr PLUGIN_CODE Slr1 FORMATS ${SOLDER_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_Effect VST3_CATEGORIES Fx Distortion Modulation
    COPY_PLUGIN_AFTER_BUILD ${SOLDER_COPY_PLUGINS})
target_sources (SolderPlugin PRIVATE ${SOLDER_PLUGIN_SOURCES})
target_compile_definitions (SolderPlugin PUBLIC ${SOLDER_DEFS})
target_link_libraries (SolderPlugin PRIVATE solder_core solder_assets juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

juce_add_gui_app (SolderApp
    PRODUCT_NAME "Solder" COMPANY_NAME "Solder" BUNDLE_ID "app.solder.standalone"
    MICROPHONE_PERMISSION_ENABLED TRUE MICROPHONE_PERMISSION_TEXT "Solder needs the audio input to play your guitar through the amp."
    DOCUMENT_EXTENSIONS solder)
target_sources (SolderApp PRIVATE app/Main.cpp ${SOLDER_PLUGIN_SOURCES})
target_compile_definitions (SolderApp PRIVATE ${SOLDER_DEFS})
target_link_libraries (SolderApp PRIVATE solder_core solder_assets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

if (SOLDER_BUILD_TESTS)
    enable_testing()
    foreach (t bench spice_compare)
        add_executable (solder_${t} tests/${t}.cpp)
        target_link_libraries (solder_${t} PRIVATE solder_core)
    endforeach()
    add_executable (solder_tests tests/unit_tests.cpp)
    target_link_libraries (solder_tests PRIVATE solder_core)
    target_compile_definitions (solder_tests PRIVATE PRESET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/presets")
    add_test (NAME core COMMAND solder_tests)
endif()
