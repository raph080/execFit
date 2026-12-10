# The fit plugins, built against the OpenUSD in OPENUSD_DIR and installed where
# OpenUSD installs its own.
cmake_minimum_required(VERSION 3.24)
project(ExecFit LANGUAGES CXX)

find_package(pxr CONFIG REQUIRED PATHS ${OPENUSD_DIR} NO_DEFAULT_PATH)
include(CTest)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/macros)
include(Public)

install(FILES plugInfo.json DESTINATION lib/usd)

add_subdirectory(fit)
add_subdirectory(execFit)
add_subdirectory(usdviewFit)
