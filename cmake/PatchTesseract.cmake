if(NOT DEFINED TESSERACT_SOURCE_FILE)
    message(FATAL_ERROR "TESSERACT_SOURCE_FILE was not provided")
endif()

file(READ "${TESSERACT_SOURCE_FILE}" _tesseract_cmake)

set(_old_block [=[
  check_leptonica_tiff_support()
  if ((NOT LEPT_TIFF_RESULT EQUAL 0) AND LEPT_TIFF_COMPILE_SUCCESS)
    message(NOTICE "Leptonica was build without TIFF support! Disabling TIFF support...")
    set(DISABLE_TIFF ON)
  elseif(NOT ${CMAKE_VERSION} VERSION_LESS "3.25")
    message(STATUS "Leptonica was build with TIFF support.")
  endif()
]=])

set(_new_block [=[
  if(NOT DISABLE_TIFF)
    check_leptonica_tiff_support()
    if ((NOT LEPT_TIFF_RESULT EQUAL 0) AND LEPT_TIFF_COMPILE_SUCCESS)
      message(NOTICE "Leptonica was build without TIFF support! Disabling TIFF support...")
      set(DISABLE_TIFF ON)
    elseif(NOT ${CMAKE_VERSION} VERSION_LESS "3.25")
      message(STATUS "Leptonica was build with TIFF support.")
    endif()
  endif()
]=])

string(FIND "${_tesseract_cmake}" "${_old_block}" _block_position)
if(_block_position EQUAL -1)
    message(FATAL_ERROR "The pinned Tesseract TIFF-check block was not found")
endif()

string(REPLACE "${_old_block}" "${_new_block}" _tesseract_cmake "${_tesseract_cmake}")
file(WRITE "${TESSERACT_SOURCE_FILE}" "${_tesseract_cmake}")
