# ExecFit: builds the patched OpenUSD, then the plugins on top of it, both in
# CMAKE_INSTALL_PREFIX (see README.md).
cmake_minimum_required(VERSION 3.24)
project(ExecFitSuperBuild LANGUAGES NONE)
include(ExternalProject)

option(BUILD_PATCHED_OPENUSD
    "Build the patched OpenUSD first; OFF: use OPENUSD_DIR" ON)
set(OPENUSD_DIR "" CACHE PATH
    "The OpenUSD to build against when BUILD_PATCHED_OPENUSD is OFF")

if(BUILD_PATCHED_OPENUSD)
    add_subdirectory(openusd)
    set(OPENUSD_DIR ${CMAKE_INSTALL_PREFIX})
    set(OPENUSD_TARGET openusd)
elseif(NOT OPENUSD_DIR)
    message(FATAL_ERROR
        "BUILD_PATCHED_OPENUSD is OFF: set OPENUSD_DIR to an OpenUSD")
endif()

ExternalProject_Add(fit
    SOURCE_DIR ${CMAKE_SOURCE_DIR}/plugin
    BINARY_DIR ${CMAKE_BINARY_DIR}/fit
    CMAKE_ARGS
        -DOPENUSD_DIR=${OPENUSD_DIR}
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
        -DCMAKE_BUILD_TYPE=Release
    BUILD_ALWAYS ON
    INSTALL_COMMAND ""
    DEPENDS ${OPENUSD_TARGET})
install(SCRIPT ${CMAKE_BINARY_DIR}/fit/cmake_install.cmake)
