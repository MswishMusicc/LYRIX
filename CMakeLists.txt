cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no extra runtime to install
project(LYRIX VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_DIR "" CACHE PATH "Path to a JUCE 8.0.10 checkout. Downloaded when empty.")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_binary_data(LyrixData SOURCES Resources/Poppins-Medium.ttf Resources/Poppins-Bold.ttf)

set(LYRIX_SOURCES
    Source/LyricModel.cpp Source/Processor.cpp Source/Look.cpp
    Source/LyricView.cpp Source/Panels.cpp Source/Editor.cpp)

function(lyrix_setup target)
    target_sources(${target} PRIVATE ${LYRIX_SOURCES})
    target_include_directories(${target} PRIVATE Source)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_MP3AUDIOFORMAT=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
        JUCE_ASIO=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    target_link_libraries(${target}
        PRIVATE LyrixData juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags $<$<NOT:$<PLATFORM_ID:Linux>>:juce::juce_recommended_lto_flags>)
endfunction()

# 1. VST3 plugin. It is an effect, so it can sit on a vocal or any other track.
juce_add_plugin(LYRIX_Plugin
    PRODUCT_NAME "LYRIX" COMPANY_NAME "Messanayah" BUNDLE_ID com.messanayah.lyrix.plugin
    PLUGIN_MANUFACTURER_CODE Mssn PLUGIN_CODE Lyrx FORMATS VST3
    IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Tools ICON_BIG Resources/icon.png COPY_PLUGIN_AFTER_BUILD FALSE)
lyrix_setup(LYRIX_Plugin)

# 2. Desktop app
juce_add_gui_app(LYRIX_App
    PRODUCT_NAME "LYRIX" COMPANY_NAME "Messanayah" BUNDLE_ID com.messanayah.lyrix
    ICON_BIG Resources/icon.png)
lyrix_setup(LYRIX_App)
target_sources(LYRIX_App PRIVATE Source/App.cpp)

# 3. Checks: timing, sync, saving, and pictures of every layout
juce_add_console_app(LYRIX_Tests PRODUCT_NAME "LyrixTests")
lyrix_setup(LYRIX_Tests)
target_sources(LYRIX_Tests PRIVATE Tests/Tests.cpp)
target_compile_definitions(LYRIX_Tests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)
