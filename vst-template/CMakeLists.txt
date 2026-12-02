# Starter VST3: a volume knob. Copy this folder, rename MyPlugin, change processBlock.
cmake_minimum_required(VERSION 3.24)
project(MyPlugin VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)

# inside the HForge folder it uses the JUCE that HForge already downloaded
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../build/_deps/juce-src/CMakeLists.txt)
    set(FETCHCONTENT_SOURCE_DIR_JUCE ${CMAKE_CURRENT_SOURCE_DIR}/../build/_deps/juce-src)
endif()
include(FetchContent)
FetchContent_Declare(juce
    URL https://github.com/juce-framework/JUCE/archive/7ff644f65d7daa1428c34b9738ebb5c449dc9172.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(juce)

juce_add_plugin(MyPlugin
    PRODUCT_NAME "MyPlugin"
    PLUGIN_MANUFACTURER_CODE Mine        # four letters, yours
    PLUGIN_CODE Plg1                     # four letters, different for every plugin
    FORMATS VST3
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_COPY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../plugins")   # where HForge looks
target_sources(MyPlugin PRIVATE Plugin.cpp)
target_compile_definitions(MyPlugin PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MyPlugin PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
