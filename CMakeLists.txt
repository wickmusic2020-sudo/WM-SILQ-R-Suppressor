cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")
project(WMSilq VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(WMSilq
  PRODUCT_NAME "WM SILQ R Suppressor"
  COMPANY_NAME "WM"
  PLUGIN_MANUFACTURER_CODE Wmus
  PLUGIN_CODE Silq
  FORMATS VST3
  VST3_CATEGORIES Fx EQ Dynamics
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(WMSilq PRIVATE Source/Processor.cpp Source/Editor.cpp)
set(DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_compile_definitions(WMSilq PUBLIC ${DEFS})
target_link_libraries(WMSilq PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

juce_add_console_app(SilqTest)
target_sources(SilqTest PRIVATE Tests/test.cpp Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(SilqTest PRIVATE ${DEFS} JucePlugin_Name="WM SILQ R Suppressor")
target_link_libraries(SilqTest PRIVATE juce::juce_audio_utils juce::juce_dsp)
