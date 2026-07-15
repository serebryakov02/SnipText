include_guard(GLOBAL)

include(FetchContent)
include(CMakePackageConfigHelpers)

function(sniptext_configure_dependencies)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build dependencies as static libraries" FORCE)

    FetchContent_Declare(qhotkey
        URL "https://github.com/Skycoder42/QHotkey/archive/refs/tags/1.5.0.tar.gz"
        URL_HASH "SHA256=e8ca5ba77ad04662c18dce8de4b37b373bcb693a7e062fca3d832bf63473b143"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL
    )
    set(QHOTKEY_EXAMPLES OFF CACHE BOOL "Do not build QHotkey examples" FORCE)
    set(QHOTKEY_INSTALL OFF CACHE BOOL "Do not install QHotkey separately" FORCE)
    set(QT_DEFAULT_MAJOR_VERSION 6 CACHE STRING "Build dependencies with Qt 6" FORCE)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
    FetchContent_MakeAvailable(qhotkey)

    if(NOT TARGET QHotkey::QHotkey)
        message(FATAL_ERROR "The pinned QHotkey source did not provide QHotkey::QHotkey.")
    endif()

    set(_qhotkey_license "${CMAKE_BINARY_DIR}/qhotkey-license.txt")
    configure_file("${qhotkey_SOURCE_DIR}/LICENSE" "${_qhotkey_license}" COPYONLY)

    # Pin dependency archives and verify them before using their contents.
    FetchContent_Declare(leptonica
        URL "https://github.com/DanBloomberg/leptonica/releases/download/1.87.0/leptonica-1.87.0.tar.gz"
        URL_HASH "SHA256=c73363397f96eb1295602bf44d708a994ad42046c791bf03ea0505d829bdb6a7"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL
    )

    set(BUILD_PROG OFF CACHE BOOL "Do not build Leptonica utilities" FORCE)
    set(ENABLE_ZLIB OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    set(ENABLE_PNG OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    set(ENABLE_GIF OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    set(ENABLE_JPEG OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    set(ENABLE_TIFF OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    set(ENABLE_WEBP OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    set(ENABLE_OPENJPEG OFF CACHE BOOL "Disable unused Leptonica image codecs" FORCE)
    FetchContent_MakeAvailable(leptonica)

    # Leptonica 1.87 generates a build-tree config that references an export
    # file created only at install time. Provide the small target-based package
    # config Tesseract needs while both projects share this build tree.
    set(_leptonica_package_directory "${CMAKE_BINARY_DIR}/SnipTextLeptonicaPackage")
    file(MAKE_DIRECTORY "${_leptonica_package_directory}")
    file(WRITE "${_leptonica_package_directory}/LeptonicaConfig.cmake"
        "set(Leptonica_FOUND TRUE)\n"
        "set(Leptonica_VERSION 1.87.0)\n"
        "set(Leptonica_LIBRARIES leptonica)\n"
        "set(Leptonica_INCLUDE_DIRS \"${leptonica_SOURCE_DIR}/src;${leptonica_BINARY_DIR}/src\")\n"
    )
    write_basic_package_version_file(
        "${_leptonica_package_directory}/LeptonicaConfigVersion.cmake"
        VERSION 1.87.0
        COMPATIBILITY SameMajorVersion
    )
    set(Leptonica_DIR "${_leptonica_package_directory}" CACHE PATH
        "Leptonica build-tree package" FORCE
    )

    FetchContent_Declare(tesseract
        URL "https://github.com/tesseract-ocr/tesseract/archive/refs/tags/5.5.2.tar.gz"
        URL_HASH "SHA256=6235ea0dae45ea137f59c09320406f5888383741924d98855bd2ce0d16b54f21"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        PATCH_COMMAND
            "${CMAKE_COMMAND}"
            "-DTESSERACT_SOURCE_FILE=<SOURCE_DIR>/CMakeLists.txt"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/PatchTesseract.cmake"
        EXCLUDE_FROM_ALL
    )

    set(BUILD_TRAINING_TOOLS OFF CACHE BOOL "Do not build Tesseract training tools" FORCE)
    set(BUILD_TESTS OFF CACHE BOOL "Do not build dependency tests" FORCE)
    set(DISABLED_LEGACY_ENGINE ON CACHE BOOL "Use the LSTM OCR engine only" FORCE)
    set(GRAPHICS_DISABLED ON CACHE BOOL "Disable Tesseract debug graphics" FORCE)
    set(DISABLE_TIFF ON CACHE BOOL "Disable unused Tesseract TIFF support" FORCE)
    set(DISABLE_ARCHIVE ON CACHE BOOL "Disable unused Tesseract archive support" FORCE)
    set(DISABLE_CURL ON CACHE BOOL "Disable unused Tesseract network support" FORCE)
    set(INSTALL_CONFIGS OFF CACHE BOOL "Do not install Tesseract CLI configs" FORCE)
    set(ENABLE_CCACHE OFF CACHE BOOL "Do not alter the parent compiler launcher" FORCE)
    set(ENABLE_PRECOMPILED_HEADERS OFF CACHE BOOL "Keep embedded builds predictable" FORCE)
    FetchContent_MakeAvailable(tesseract)

    if(NOT TARGET libtesseract)
        message(FATAL_ERROR "The pinned Tesseract source did not provide libtesseract.")
    endif()

    # Upstream's build target omits the directory containing its generated
    # public version header. Export it to consumers of the embedded library.
    target_include_directories(libtesseract BEFORE PUBLIC
        "$<BUILD_INTERFACE:${tesseract_BINARY_DIR}/include>"
    )

    set(SNIPTEXT_OCR_LANGUAGES "eng" CACHE STRING
        "Semicolon-separated Tesseract language codes to bundle (for example: eng;deu)"
    )
    if(SNIPTEXT_OCR_LANGUAGES STREQUAL "")
        message(FATAL_ERROR "SNIPTEXT_OCR_LANGUAGES must contain at least one language code.")
    endif()

    set(_tessdata_revision "87416418657359cb625c412a48b6e1d6d41c29bd")
    set(_tessdata_directory "${CMAKE_BINARY_DIR}/tessdata")
    file(MAKE_DIRECTORY "${_tessdata_directory}")

    set(_tessdata_files)
    set(_language_codes)
    foreach(_language IN LISTS SNIPTEXT_OCR_LANGUAGES)
        string(STRIP "${_language}" _language)
        if(NOT _language MATCHES "^[A-Za-z0-9_]+$")
            message(FATAL_ERROR "Invalid Tesseract language code: '${_language}'")
        endif()

        set(_language_file "${_tessdata_directory}/${_language}.traineddata")
        set(_language_url
            "https://raw.githubusercontent.com/tesseract-ocr/tessdata_fast/${_tessdata_revision}/${_language}.traineddata"
        )

        set(_download_required TRUE)
        if(EXISTS "${_language_file}")
            if(_language STREQUAL "eng")
                file(SHA256 "${_language_file}" _existing_hash)
                if(_existing_hash STREQUAL "7d4322bd2a7749724879683fc3912cb542f19906c83bcc1a52132556427170b2")
                    set(_download_required FALSE)
                endif()
            else()
                set(_download_required FALSE)
            endif()
        endif()

        if(_download_required)
            message(STATUS "Downloading pinned Tesseract language model: ${_language}")
            if(_language STREQUAL "eng")
                file(DOWNLOAD "${_language_url}" "${_language_file}"
                    EXPECTED_HASH "SHA256=7d4322bd2a7749724879683fc3912cb542f19906c83bcc1a52132556427170b2"
                    STATUS _download_status
                    TLS_VERIFY ON
                )
            else()
                # The full tessdata commit pins optional models requested by a
                # developer. English, the release default, is also hash-checked.
                file(DOWNLOAD "${_language_url}" "${_language_file}"
                    STATUS _download_status
                    TLS_VERIFY ON
                )
            endif()

            list(GET _download_status 0 _download_code)
            list(GET _download_status 1 _download_message)
            if(NOT _download_code EQUAL 0)
                file(REMOVE "${_language_file}")
                message(FATAL_ERROR
                    "Could not download Tesseract language '${_language}': ${_download_message}"
                )
            endif()
        endif()

        list(APPEND _tessdata_files "${_language_file}")
        list(APPEND _language_codes "${_language}")
    endforeach()

    string(JOIN "+" _language_spec ${_language_codes})

    set(_license_files
        "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        "${_qhotkey_license}"
        "${tesseract_SOURCE_DIR}/LICENSE"
        "${leptonica_SOURCE_DIR}/leptonica-license.txt"
    )

    set(SNIPTEXT_TESSDATA_FILES "${_tessdata_files}" PARENT_SCOPE)
    set(SNIPTEXT_OCR_LANGUAGE_SPEC "${_language_spec}" PARENT_SCOPE)
    set(SNIPTEXT_LICENSE_FILES "${_license_files}" PARENT_SCOPE)
endfunction()
