set(CPACK_PACKAGE_NAME "${PROJECT_NAME}"
    CACHE STRING "The resulting package name"
)

set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Paper Mario 64 PC port"
    CACHE STRING "Package description for the package metadata"
)
set(CPACK_PACKAGE_VENDOR "PaperBoat")

set(CPACK_VERBATIM_VARIABLES YES)

set(CPACK_PACKAGE_INSTALL_DIRECTORY ${CPACK_PACKAGE_NAME})
set(CPACK_OUTPUT_FILE_PREFIX "${CMAKE_SOURCE_DIR}/_packages")

set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION_MAJOR}.${CPACK_PACKAGE_VERSION_MINOR}.${CPACK_PACKAGE_VERSION_PATCH}")

set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CPACK_EXTERNAL_ENABLE_STAGING YES)
    set(CPACK_EXTERNAL_PACKAGE_SCRIPT "${PROJECT_BINARY_DIR}/appimage-generate.cmake")
    if (CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
        set(CPACK_APPIMAGE_RUNTIME_ARCH "aarch64")
        set(CPACK_APPIMAGE_RUNTIME_SHA256 "00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444")
    else()
        set(CPACK_APPIMAGE_RUNTIME_ARCH "x86_64")
        set(CPACK_APPIMAGE_RUNTIME_SHA256 "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d")
    endif()
    set(CPACK_APPIMAGE_RUNTIME_URL
        "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-${CPACK_APPIMAGE_RUNTIME_ARCH}")

    file(GENERATE
      OUTPUT "${PROJECT_BINARY_DIR}/appimage-generate.cmake"
      CONTENT [[
# GitHub's release downloads fail now and then for a minute or two (HTTP
# errors on CI runners), which used to fail the whole Linux job. Try up to five
# times, waiting 15, 30, 45 and 60 s in between. A SHA-256, when given, is
# checked after each attempt rather than with EXPECTED_HASH, which aborts on
# the first failed download instead of letting us retry.
function(paperboat_download url destination)
  set(expected_sha256 "${ARGV2}")
  get_filename_component(name "${destination}" NAME)
  foreach(attempt RANGE 1 5)
    file(DOWNLOAD "${url}" "${destination}"
        INACTIVITY_TIMEOUT 30
        STATUS download_status
        LOG download_log)
    list(GET download_status 0 download_code)
    if (download_code EQUAL 0)
      if (expected_sha256 STREQUAL "")
        return()
      endif()
      file(SHA256 "${destination}" actual_sha256)
      if (actual_sha256 STREQUAL expected_sha256)
        return()
      endif()
      message(WARNING "${name}: SHA-256 ${actual_sha256}, expected ${expected_sha256} (attempt ${attempt}/5)")
    else()
      list(GET download_status 1 download_error)
      message(WARNING "${name}: download failed: ${download_error} (attempt ${attempt}/5)")
    endif()
    file(REMOVE "${destination}")
    if (attempt LESS 5)
      math(EXPR delay "15 * ${attempt}")
      execute_process(COMMAND ${CMAKE_COMMAND} -E sleep ${delay})
    endif()
  endforeach()
  message(FATAL_ERROR "Could not download ${url} after 5 attempts. Last log:\n${download_log}")
endfunction()

find_program(LINUXDEPLOY_EXECUTABLE
  NAMES linuxdeploy linuxdeploy-x86_64.AppImage
  PATHS ${CPACK_PACKAGE_DIRECTORY}/linuxdeploy)

if (NOT LINUXDEPLOY_EXECUTABLE)
  message(STATUS "Downloading linuxdeploy")
  set(LINUXDEPLOY_EXECUTABLE ${CPACK_PACKAGE_DIRECTORY}/linuxdeploy/linuxdeploy)
  paperboat_download(
      https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20240109-1/linuxdeploy-x86_64.AppImage
      ${LINUXDEPLOY_EXECUTABLE})
  execute_process(COMMAND chmod +x ${LINUXDEPLOY_EXECUTABLE} COMMAND_ECHO STDOUT)
endif()

set(APPIMAGE_RUNTIME ${CPACK_PACKAGE_DIRECTORY}/linuxdeploy/runtime-${CPACK_APPIMAGE_RUNTIME_ARCH})

if (NOT EXISTS ${APPIMAGE_RUNTIME})
  message(STATUS "Downloading AppImage runtime")
  paperboat_download(${CPACK_APPIMAGE_RUNTIME_URL} ${APPIMAGE_RUNTIME} ${CPACK_APPIMAGE_RUNTIME_SHA256})
endif()

execute_process(
  COMMAND
    ${CMAKE_COMMAND} -E env
      OUTPUT=${CPACK_PACKAGE_FILE_NAME}.AppImage
      VERSION=$<IF:$<BOOL:${CPACK_PACKAGE_VERSION}>,${CPACK_PACKAGE_VERSION},0.1.0>
      LDAI_RUNTIME_FILE=${APPIMAGE_RUNTIME}
      NO_STRIP=true
    ${LINUXDEPLOY_EXECUTABLE}
    --appimage-extract-and-run
    --appdir=${CPACK_TEMPORARY_DIRECTORY}
    --executable=$<TARGET_FILE:Paperboat>
    $<$<BOOL:$<TARGET_PROPERTY:Paperboat,APPIMAGE_DESKTOP_FILE>>:--desktop-file=$<TARGET_PROPERTY:Paperboat,APPIMAGE_DESKTOP_FILE>>
    $<$<BOOL:$<TARGET_PROPERTY:Paperboat,APPIMAGE_ICON_FILE>>:--icon-file=$<TARGET_PROPERTY:Paperboat,APPIMAGE_ICON_FILE>>
    --output=appimage
    --verbosity=2
  RESULT_VARIABLE LINUXDEPLOY_RESULT)

if (NOT LINUXDEPLOY_RESULT EQUAL 0)
  message(FATAL_ERROR "linuxdeploy failed with ${LINUXDEPLOY_RESULT}")
endif()
]])
endif()

include(CPack)
