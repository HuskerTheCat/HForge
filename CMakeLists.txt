cmake_minimum_required(VERSION 3.24)
project(HForge VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/bigobj /utf-8)
endif()

include(FetchContent)

# pinned zips, way smaller than cloning the whole history
FetchContent_Declare(juce
    URL https://github.com/juce-framework/JUCE/archive/7ff644f65d7daa1428c34b9738ebb5c449dc9172.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(tracktion
    URL https://github.com/Tracktion/tracktion_engine/archive/691df2a80294ac331a3e09c0a4b6db1d53ef8d72.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR modules)

if(WIN32)
    FetchContent_Declare(webview2
        URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3485.44/microsoft.web.webview2.1.0.3485.44.nupkg
        DOWNLOAD_NAME webview2.zip
        SOURCE_DIR ${CMAKE_BINARY_DIR}/nuget/Microsoft.Web.WebView2)
    FetchContent_MakeAvailable(webview2)
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION ${CMAKE_BINARY_DIR}/nuget)
endif()

# plays .sf2 instruments, one header
FetchContent_Declare(tsf
    URL https://github.com/schellingb/TinySoundFont/archive/a3621a19c6504885cd9583e6e26c35bc954fc8ec.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

FetchContent_MakeAvailable(juce tracktion tsf)

# free instruments by S. Christian Collins, drop your own .sf2 files in the same folder
# (only downloads if it's missing or broken)
file(DOWNLOAD
    https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d5e5efaef08d02be50dcda8d552478fa60/GeneralUser-GS.sf2
    ${CMAKE_SOURCE_DIR}/instruments/GeneralUser-GS.sf2
    EXPECTED_HASH SHA256=9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe
    SHOW_PROGRESS)

# starter drum kit and pitched sounds, made from scratch (drop your own in the same folder)
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/samples/Starter\ Kit/kick.wav)
    execute_process(COMMAND node tools/makeSamples.mjs
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMAND_ERROR_IS_FATAL ANY)
endif()

# Engine code shared by the app and the tests
add_library(hforge_engine INTERFACE)
target_sources(hforge_engine INTERFACE
    engine/Song.cpp
    engine/AudioPeaks.cpp
    engine/Loops.cpp
    engine/Samples.cpp
    engine/Levels.cpp
    engine/Loudness.cpp
    engine/MicCalibration.cpp
    engine/Sends.cpp
    engine/PitchDetector.cpp
    engine/HumNotes.cpp
    engine/Commands.cpp
    engine/SongState.cpp
    engine/Instruments.cpp
    engine/SoundFontPlugin.cpp
    engine/SynthPlugin.cpp
    engine/Synths.cpp
    engine/MidiTools.cpp
    engine/Effects.cpp
    engine/Fx.cpp
    engine/Plugins.cpp
    engine/Automation.cpp
    engine/TsfImplementation.cpp)
target_include_directories(hforge_engine INTERFACE engine ${tsf_SOURCE_DIR})
target_compile_definitions(hforge_engine INTERFACE
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1
    TRACKTION_AIR_WINDOWS=1
    TRACKTION_ENABLE_LIBLAME=1
    TRACKTION_ENABLE_TIMESTRETCH_SIGNALSMITH=1   # time and pitch stretching, ships inside Tracktion
    _USE_MATH_DEFINES       # airwindows wants M_PI on windows
)
target_link_libraries(hforge_engine INTERFACE
    tracktion::tracktion_engine
    juce::juce_audio_devices
    juce::juce_audio_utils
    juce::juce_recommended_config_flags)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(hforge_engine INTERFACE atomic)
endif()

# Screen (TypeScript) -> ui/dist, baked into the app
set(UI ${CMAKE_SOURCE_DIR}/ui)
set(UI_OUT ${UI}/dist/index.html ${UI}/dist/app.js ${UI}/dist/style.css
    ${UI}/dist/synth.html ${UI}/dist/synth.js ${UI}/dist/synth.css)
file(GLOB UI_SOURCES CONFIGURE_DEPENDS ${UI}/src/*)
if(WIN32)
    set(NPM npm.cmd)
else()
    set(NPM npm)
endif()
add_custom_command(OUTPUT ${UI_OUT}
    COMMAND ${NPM} ci
    COMMAND ${CMAKE_COMMAND} -E env JUCE_DIR=${juce_SOURCE_DIR} ${NPM} run build
    DEPENDS ${UI_SOURCES} ${UI}/package.json ${UI}/package-lock.json ${UI}/build.mjs ${UI}/tsconfig.json
    WORKING_DIRECTORY ${UI}
    VERBATIM)
juce_add_binary_data(hforge_ui SOURCES ${UI_OUT})

juce_add_gui_app(HForge
    PRODUCT_NAME "HForge"
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/hforge-icon.png")
target_sources(HForge PRIVATE app/Main.cpp app/MainView.cpp app/PluginWindow.cpp app/SynthWindow.cpp app/SongFolders.cpp app/NoteListener.cpp)
target_compile_definitions(HForge PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_APPLICATION_NAME_STRING="HForge"
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
target_link_libraries(HForge PRIVATE hforge_engine hforge_ui juce::juce_gui_extra)

# a fresh Windows has no C++ runtime, so its DLLs go next to HForge.exe and the installer takes them along
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
add_custom_command(TARGET HForge POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} $<TARGET_FILE_DIR:HForge>)

# two tiny VST3s so the tests have real plugins to load
function(test_plugin name code is_synth)
    juce_add_plugin(${name}
        PRODUCT_NAME "${name}"
        PLUGIN_MANUFACTURER_CODE Hfrg
        PLUGIN_CODE ${code}
        FORMATS VST3
        IS_SYNTH ${is_synth}
        NEEDS_MIDI_INPUT ${is_synth}
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${name} PRIVATE tests/TestPlugin.cpp)
    target_compile_definitions(${name} PUBLIC TEST_SYNTH=$<BOOL:${is_synth}>
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${name} PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endfunction()
test_plugin(HForgeTestSynth Tsyn TRUE)
test_plugin(HForgeTestGain Tgan FALSE)

# a "plugin" that crashes when it loads, in a folder of its own laid out like a real .vst3
add_library(HForgeCrashPlugin MODULE tests/CrashPlugin.cpp)
set_target_properties(HForgeCrashPlugin PROPERTIES PREFIX "" SUFFIX ".vst3"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/crash-plugin/HForgeCrashPlugin.vst3/Contents/x86_64-win/$<0:>)

juce_add_console_app(HForgeTests)
target_sources(HForgeTests PRIVATE tests/EngineTests.cpp)
target_compile_definitions(HForgeTests PRIVATE JUCE_WEB_BROWSER=0
    TEST_SYNTH_FILE="$<TARGET_FILE:HForgeTestSynth_VST3>"
    TEST_GAIN_FILE="$<TARGET_FILE:HForgeTestGain_VST3>"
    CRASH_PLUGIN_FILE="$<TARGET_FILE:HForgeCrashPlugin>")
add_dependencies(HForgeTests HForgeTestSynth_VST3 HForgeTestGain_VST3 HForgeCrashPlugin)
target_link_libraries(HForgeTests PRIVATE hforge_engine)

enable_testing()
add_test(NAME engine COMMAND HForgeTests)

# the exe looks for instruments, samples, synths, loops, plugins and lib right next to itself,
# so dev builds get folder links to the ones in the repo
foreach(target HForge HForgeTests)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -DOUT=$<TARGET_FILE_DIR:${target}> -DSRC=${CMAKE_SOURCE_DIR}
            -P ${CMAKE_SOURCE_DIR}/tools/linkData.cmake
        VERBATIM)
endforeach()
