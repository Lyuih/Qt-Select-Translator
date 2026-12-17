cmake_minimum_required(VERSION 3.19)
project(translate LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

qt_add_executable(translate
    WIN32 MACOSX_BUNDLE
    main.cpp
    core/ConfigManager.h
    core/ConfigManager.cpp
    core/LanguageCatalog.h
    core/TranslationResult.h
    ui/TrayController.cpp
    ui/TrayController.h
    network/TranslatorService.cpp
    network/TranslatorService.h
    ui/TestWindow.cpp ui/TestWindow.h
    hook/SelectionMonitor.cpp hook/SelectionMonitor.h
    ui/FloatingButton.cpp ui/FloatingButton.h
    ui/TranslationPopup.cpp ui/TranslationPopup.h
    ui/SettingsDialog.cpp ui/SettingsDialog.h
)

qt_add_resources(translate "tray_icons"
    PREFIX "/"
    FILES assets/aitranslator.ico
)

target_link_libraries(translate
    PRIVATE
        Qt::Core
        Qt::Widgets
)

install(TARGETS translate
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET translate
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

target_include_directories(translate PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/translate)

target_link_libraries(translate PRIVATE
    Qt6::Network
    Qt6::Widgets
)

if(WIN32)
    set_target_properties(translate PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(translate PRIVATE user32)
endif()
