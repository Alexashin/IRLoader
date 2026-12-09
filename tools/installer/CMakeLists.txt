# Окно установки: вид и шаги как у Samplit Installer. Внутри лежит движок (Inno Setup, tools/setup/irloader.iss),
# окно запускает его тихо. Собирается только с -DIRLOADER_PAYLOAD=<движок.exe>, это делает tools/make_setup.ps1
juce_add_binary_data(IRLoaderPayload
    HEADER_NAME PayloadData.h
    NAMESPACE PayloadData
    SOURCES "${IRLOADER_PAYLOAD}")

function(irloader_setup_target target)
    target_include_directories(${target} PRIVATE "${CMAKE_SOURCE_DIR}/Source")
    target_compile_definitions(${target} PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        IRLOADER_VERSION="${PROJECT_VERSION}")
    target_link_libraries(${target}
        PRIVATE
            IRLoaderAssets
            IRLoaderPayload
            juce::juce_gui_basics
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endfunction()

juce_add_gui_app(IRLoaderSetup
    PRODUCT_NAME      "IRLoader 2 Setup"
    VERSION           "${PROJECT_VERSION}"
    COMPANY_NAME      "Studio600ru"
    COMPANY_COPYRIGHT "Copyright (C) 2026 Studio600ru"
    ICON_BIG          "${CMAKE_SOURCE_DIR}/assets/icon-512.png"
    ICON_SMALL        "${CMAKE_SOURCE_DIR}/assets/icon-48.png")
target_sources(IRLoaderSetup PRIVATE Main.cpp Wizard.h)
irloader_setup_target(IRLoaderSetup)

juce_add_console_app(IRLoaderSetupSnapshot)
target_sources(IRLoaderSetupSnapshot PRIVATE Snapshot.cpp Wizard.h)
irloader_setup_target(IRLoaderSetupSnapshot)
target_compile_definitions(IRLoaderSetupSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)
