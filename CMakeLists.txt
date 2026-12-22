cmake_minimum_required(VERSION 3.28)

if (NOT DEFINED KOMPOSE_PROJECT_VERSION OR KOMPOSE_PROJECT_VERSION STREQUAL "")
    set(KOMPOSE_PROJECT_VERSION "0.0.0")
endif ()

string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" KOMPOSE_CMAKE_VERSION "${KOMPOSE_PROJECT_VERSION}")

if (KOMPOSE_CMAKE_VERSION STREQUAL "")
    message(FATAL_ERROR "invalid project version: ${KOMPOSE_PROJECT_VERSION}")
endif ()

project(kompose
        LANGUAGES C CXX
        VERSION "${KOMPOSE_CMAKE_VERSION}"
)

set(PROJECT_NAME "Kompose")
set(PROJECT_TITLE "Kotlin build tool")

string(TIMESTAMP BUILD_DATE "%d/%m/%Y")
set(PROJECT_BUILD_DATE "${BUILD_DATE}")

set(JAVA_OS_NAME "${CMAKE_SYSTEM_NAME}")
set(JAVA_OS_VERSION "${CMAKE_SYSTEM_VERSION}")

if (WIN32)
    set(JAVA_OS_FAMILY "windows")
elseif (APPLE)
    set(JAVA_OS_FAMILY "unix,macos")
elseif (LINUX)
    set(JAVA_OS_FAMILY "unix,linux")
elseif (UNIX)
    set(JAVA_OS_FAMILY "unix")
else ()
    set(JAVA_OS_FAMILY "unknown")
endif ()

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" PROCESSOR)

if (PROCESSOR STREQUAL "x86")
    set(JAVA_OS_ARCH "x86")
elseif (PROCESSOR STREQUAL "x86_64")
    set(JAVA_OS_ARCH "x86,x86_64,amd64")
elseif (PROCESSOR STREQUAL "amd64")
    set(JAVA_OS_ARCH "x86,x86_64,amd64")
else ()
    set(JAVA_OS_ARCH "${PROCESSOR}")
endif ()

configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/definitions/version.hxx.in"
        "${CMAKE_CURRENT_BINARY_DIR}/version.hxx"
        @ONLY
)

set(TOOLKIT_HTTP_NO_TLS OFF)

add_subdirectory(deps/toolkit)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenSSL REQUIRED)

file(GLOB_RECURSE SRC "src/*.cxx")
add_executable(kompose ${SRC})

target_include_directories(kompose PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}"
        "include"
)

target_link_libraries(kompose PRIVATE
        toolkit::core
        toolkit::args
        toolkit::http
        toolkit::json
        toolkit::toml
        toolkit::xml
        OpenSSL::SSL
)

if (WIN32)
    install(TARGETS kompose
            RUNTIME_DEPENDENCIES
            PRE_EXCLUDE_REGEXES
            "api-ms-*"
            "ext-ms-*"
            POST_EXCLUDE_REGEXES
            ".*system32/.*"
            ".*System32/.*"
            RUNTIME DESTINATION bin
    )
elseif (APPLE)
    install(TARGETS kompose
            RUNTIME_DEPENDENCIES
            FRAMEWORK DESTINATION lib
    )
elseif (UNIX)
    install(TARGETS kompose)
endif ()

set(CPACK_PACKAGE_VENDOR "Scriptor25")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_TITLE}")
set(CPACK_PACKAGE_VERSION "${KOMPOSE_PROJECT_VERSION}")

set(CPACK_GENERATOR "TGZ")
set(CPACK_SOURCE_GENERATOR "TGZ")

if (WIN32)
    string(APPEND CPACK_GENERATOR ";ZIP;INNOSETUP")
    string(APPEND CPACK_SOURCE_GENERATOR ";ZIP")
elseif (APPLE)
    string(APPEND CPACK_GENERATOR ";STGZ")
elseif (UNIX)
    string(APPEND CPACK_GENERATOR ";STGZ;RPM")
endif ()

include(CPack)
