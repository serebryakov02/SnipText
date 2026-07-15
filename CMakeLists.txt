cmake_minimum_required(VERSION 3.28)

project(SnipText VERSION 0.1.0 LANGUAGES C CXX)

if(NOT APPLE)
    message(FATAL_ERROR "SnipText currently supports macOS only.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt Creator supplies its selected Qt installation automatically. For a plain
# Homebrew shell, locate the keg-only Qt prefix as a convenience fallback.
find_package(Qt6 6.10 QUIET COMPONENTS Widgets)
if(NOT Qt6_FOUND)
    find_program(SNIPTEXT_BREW_EXECUTABLE brew)
    if(SNIPTEXT_BREW_EXECUTABLE)
        execute_process(
            COMMAND "${SNIPTEXT_BREW_EXECUTABLE}" --prefix qt
            RESULT_VARIABLE _brew_qt_result
            OUTPUT_VARIABLE _brew_qt_prefix
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        if(_brew_qt_result EQUAL 0 AND EXISTS "${_brew_qt_prefix}")
            list(PREPEND CMAKE_PREFIX_PATH "${_brew_qt_prefix}")
        endif()
    endif()
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS Widgets)

include(cmake/SnipTextDependencies.cmake)
sniptext_configure_dependencies()

qt_standard_project_setup()

qt_add_executable(SnipText MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    traycontroller.cpp
    traycontroller.h
    selectionoverlay.cpp
    selectionoverlay.h
    capturesession.cpp
    capturesession.h
    ocrservice.cpp
    ocrservice.h
    resources/icons/sniptext-tray.svg
)

# Keep the SVG as the editable source while embedding PNG sizes at runtime.
# This avoids requiring Qt's SVG plugin in the deliberately minimal app bundle.
qt_add_resources(SnipText "sniptext_resources"
    PREFIX "/"
    FILES
        resources/icons/sniptext-tray.png
        resources/icons/sniptext-tray@2x.png
)

target_link_libraries(SnipText PRIVATE
    Qt6::Widgets
    QHotkey::QHotkey
    libtesseract
)

target_compile_definitions(SnipText PRIVATE
    SNIPTEXT_OCR_LANGUAGE_SPEC="${SNIPTEXT_OCR_LANGUAGE_SPEC}"
)

set_source_files_properties(${SNIPTEXT_TESSDATA_FILES} PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources/tessdata"
)
set_source_files_properties(${SNIPTEXT_LICENSE_FILES} PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources/licenses"
)
target_sources(SnipText PRIVATE
    ${SNIPTEXT_TESSDATA_FILES}
    ${SNIPTEXT_LICENSE_FILES}
)

set_target_properties(SnipText PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "SnipText"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.serebryakov02.SnipText"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"

    # macOS reads LSUIElement from this source-controlled Info.plist at launch.
    # It makes SnipText a menu-bar agent app, so it does not appear in the Dock
    # while the tray icon remains the application's main entry point.
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in"
)

include(CTest)
if(BUILD_TESTING)
    add_executable(SnipTextOcrSmoke
        tests/ocr_smoke.cpp
        ocrservice.cpp
        ocrservice.h
    )
    target_link_libraries(SnipTextOcrSmoke PRIVATE
        Qt6::Gui
        libtesseract
    )
    add_test(NAME ocr-smoke
        COMMAND SnipTextOcrSmoke "${CMAKE_BINARY_DIR}/tessdata" "${SNIPTEXT_OCR_LANGUAGE_SPEC}"
    )
endif()

include(GNUInstallDirs)
install(TARGETS SnipText
    BUNDLE DESTINATION .
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

# macdeployqt otherwise copies every plugin in a Homebrew Qt installation,
# including unrelated plugins whose optional Qt modules may not be installed.
# Deploy only the Cocoa platform integration and native macOS widget style.
get_target_property(_qtpaths_executable Qt6::qtpaths IMPORTED_LOCATION)
if(NOT EXISTS "${_qtpaths_executable}")
    get_target_property(_qtpaths_executable Qt6::qtpaths IMPORTED_LOCATION_RELEASE)
endif()
execute_process(
    COMMAND "${_qtpaths_executable}" --query QT_INSTALL_PLUGINS
    RESULT_VARIABLE _qt_plugin_query_result
    OUTPUT_VARIABLE _qt_plugin_directory
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT _qt_plugin_query_result EQUAL 0 OR NOT EXISTS "${_qt_plugin_directory}")
    message(FATAL_ERROR "Could not locate the selected Qt installation's plugin directory.")
endif()

set(_qt_cocoa_plugin "${_qt_plugin_directory}/platforms/libqcocoa.dylib")
set(_qt_mac_style_plugin "${_qt_plugin_directory}/styles/libqmacstyle.dylib")
foreach(_qt_plugin IN ITEMS "${_qt_cocoa_plugin}" "${_qt_mac_style_plugin}")
    if(NOT EXISTS "${_qt_plugin}")
        message(FATAL_ERROR "Required Qt macOS plugin is missing: ${_qt_plugin}")
    endif()
endforeach()

install(FILES "${_qt_cocoa_plugin}"
    DESTINATION "SnipText.app/Contents/PlugIns/platforms"
)
install(FILES "${_qt_mac_style_plugin}"
    DESTINATION "SnipText.app/Contents/PlugIns/styles"
)

qt_generate_deploy_app_script(
    TARGET SnipText
    OUTPUT_SCRIPT SNIPTEXT_DEPLOY_SCRIPT
    NO_UNSUPPORTED_PLATFORM_ERROR
    NO_PLUGINS
    DEPLOY_TOOL_OPTIONS
        "-executable=SnipText.app/Contents/PlugIns/platforms/libqcocoa.dylib"
        "-executable=SnipText.app/Contents/PlugIns/styles/libqmacstyle.dylib"
)
install(SCRIPT "${SNIPTEXT_DEPLOY_SCRIPT}")

set(CPACK_GENERATOR "DragNDrop")
set(CPACK_PACKAGE_NAME "SnipText")
set(CPACK_PACKAGE_VENDOR "serebryakov02")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "SnipText-${PROJECT_VERSION}-macOS")
set(CPACK_DMG_VOLUME_NAME "SnipText")
include(CPack)
