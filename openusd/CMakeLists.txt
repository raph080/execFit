# OpenUSD with OpenExec and usdview, patched with openexec-skel.patch and
# installed into the install prefix as it builds.
set(USD_TAG "v26.11.1" CACHE STRING
    "OpenUSD tag or commit the patch applies to")
set(USD_EXTRA_ARGS "--no-examples --no-tutorials" CACHE STRING
    "More build_usd.py options")
separate_arguments(USD_EXTRA_ARGS)

ExternalProject_Add(openusd
    GIT_REPOSITORY https://github.com/PixarAnimationStudios/OpenUSD.git
    GIT_TAG ${USD_TAG}
    GIT_SHALLOW ON
    UPDATE_COMMAND ""
    PATCH_COMMAND git apply ${CMAKE_CURRENT_SOURCE_DIR}/openexec-skel.patch
    CONFIGURE_COMMAND ""
    BUILD_IN_SOURCE ON
    BUILD_COMMAND
        python3 build_scripts/build_usd.py
            --build-variant release
            --usdview
            ${USD_EXTRA_ARGS}
            --src ${CMAKE_CURRENT_BINARY_DIR}/src
            --build ${CMAKE_CURRENT_BINARY_DIR}/build
            ${CMAKE_INSTALL_PREFIX}
    INSTALL_COMMAND "")
