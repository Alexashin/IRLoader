cmake_minimum_required(VERSION 3.22)
project(RefRender VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(REPO_ROOT "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(REF_SOURCE_DIR "${REPO_ROOT}/build/ref-src/Source" CACHE PATH "Исходники 0fc4d2d")
set(IRLOADER_JUCE_DIR "${REPO_ROOT}/../AudioPlugins_Workspace/libs/JUCE" CACHE PATH "Исходники JUCE")
add_subdirectory("${IRLOADER_JUCE_DIR}" juce EXCLUDE_FROM_ALL)

juce_add_console_app(RefRender PRODUCT_NAME "RefRender")
target_sources(RefRender PRIVATE RefRender.cpp
    "${REF_SOURCE_DIR}/PluginProcessor.cpp"
    "${REF_SOURCE_DIR}/PluginEditor.cpp"
    "${REF_SOURCE_DIR}/components/CustomLookAndFeel.cpp"
    "${REF_SOURCE_DIR}/components/MainControlsComponent.cpp"
    "${REF_SOURCE_DIR}/components/MissingFilesWindow.cpp"
    "${REF_SOURCE_DIR}/components/SlotComponent.cpp")
target_include_directories(RefRender PRIVATE "${REF_SOURCE_DIR}" "${REPO_ROOT}/tests")
target_compile_definitions(RefRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1 JucePlugin_Name="IRLoader" JucePlugin_Manufacturer="studio600")
target_link_libraries(RefRender PRIVATE juce::juce_audio_utils juce::juce_dsp
    juce::juce_recommended_config_flags)
