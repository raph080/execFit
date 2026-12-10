# An attempt at OpenUSD's pxr_plugin, pxr_build_test and pxr_register_test:
# rename fit_ to pxr_ to move into OpenUSD.

# fit_plugin, as pxr_plugin: the library, its resources and its Python package.
function(fit_plugin NAME)
    set(multiValueArgs
        PRIVATE_HEADERS
        CPPFILES
        LIBRARIES
        RESOURCE_FILES
        PYMODULE_FILES
        PYMODULE_CPPFILES
    )
    cmake_parse_arguments(args "" "" "${multiValueArgs}" ${ARGN})

    set(PLUG_INFO_ROOT "..")
    set(PLUG_INFO_RESOURCE_PATH "resources")
    if(args_CPPFILES)
        add_library(${NAME} SHARED ${args_CPPFILES})
        target_compile_features(${NAME} PRIVATE cxx_std_17)
        target_link_libraries(${NAME} PRIVATE ${args_LIBRARIES})

        # Copied to include/<PXR_PREFIX>/<name>, as OpenUSD's headers are, to be
        # included by their full path.
        set(headerDir ${PROJECT_BINARY_DIR}/include/${PXR_PREFIX}/${NAME})
        foreach(header ${args_PRIVATE_HEADERS})
            configure_file(${header} ${headerDir}/${header} COPYONLY)
        endforeach()
        target_include_directories(${NAME}
            PRIVATE ${PROJECT_BINARY_DIR}/include)

        # Built with its install rpath, which install cannot add twice.
        set_target_properties(${NAME} PROPERTIES
            INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
            INSTALL_RPATH_USE_LINK_PATH ON
            BUILD_WITH_INSTALL_RPATH ON)
        install(TARGETS ${NAME} LIBRARY DESTINATION lib)
        set(libraryName
            ${CMAKE_SHARED_LIBRARY_PREFIX}${NAME}${CMAKE_SHARED_LIBRARY_SUFFIX})
        set(PLUG_INFO_LIBRARY_PATH "../../${libraryName}")
    endif()

    foreach(f ${args_RESOURCE_FILES})
        string(REPLACE ":" ";" f ${f})
        list(GET f 0 src)
        list(GET f -1 dst)
        get_filename_component(dir ${dst} DIRECTORY)
        get_filename_component(name ${dst} NAME)
        if(name STREQUAL "plugInfo.json")
            configure_file(${src} ${dst} @ONLY)
            set(src ${CMAKE_CURRENT_BINARY_DIR}/${dst})
        endif()
        install(FILES ${src}
            DESTINATION lib/usd/${NAME}/resources/${dir}
            RENAME ${name})
    endforeach()

    set(pythonVersion ${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR})
    set(sitePackages lib/python${pythonVersion}/site-packages/${NAME})
    install(FILES ${args_PYMODULE_FILES} DESTINATION ${sitePackages})

    if(args_PYMODULE_CPPFILES)
        add_library(_${NAME} MODULE ${args_PYMODULE_CPPFILES})
        target_compile_features(_${NAME} PRIVATE cxx_std_17)
        target_link_libraries(_${NAME} PRIVATE python ${args_LIBRARIES})
        # From site-packages/<name> up to lib, as OpenUSD's Python modules do.
        set_target_properties(_${NAME} PROPERTIES
            PREFIX "" SUFFIX ".so"
            INSTALL_RPATH
                "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>/../../.."
            INSTALL_RPATH_USE_LINK_PATH ON
            BUILD_WITH_INSTALL_RPATH ON)
        install(TARGETS _${NAME} LIBRARY DESTINATION ${sitePackages})
    endif()
endfunction()

# fit_build_test, as pxr_build_test: the test program, installed in tests/.
function(fit_build_test NAME)
    if(NOT BUILD_TESTING)
        return()
    endif()
    cmake_parse_arguments(args "" "" "CPPFILES;LIBRARIES" ${ARGN})

    add_executable(${NAME} ${args_CPPFILES})
    target_compile_features(${NAME} PRIVATE cxx_std_17)
    target_link_libraries(${NAME} PRIVATE ${args_LIBRARIES})
    set_target_properties(${NAME} PROPERTIES
        INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>/../lib"
        INSTALL_RPATH_USE_LINK_PATH ON
        BUILD_WITH_INSTALL_RPATH ON)
    install(TARGETS ${NAME} RUNTIME DESTINATION tests)
endfunction()

# fit_register_test, as pxr_register_test: the test runs in its installed
# TESTENV, which it must not write to.
function(fit_register_test NAME)
    if(NOT BUILD_TESTING)
        return()
    endif()
    cmake_parse_arguments(args "" "COMMAND;TESTENV" "ENV" ${ARGN})

    separate_arguments(command NATIVE_COMMAND "${args_COMMAND}")
    add_test(NAME ${NAME} COMMAND ${command})
    set_tests_properties(${NAME} PROPERTIES
        ENVIRONMENT
            "PXR_PLUGINPATH_NAME=${CMAKE_INSTALL_PREFIX}/lib/usd;${args_ENV}")

    if(args_TESTENV)
        get_filename_component(testenv ${args_TESTENV} ABSOLUTE)
        get_filename_component(testenvName ${testenv} NAME)
        install(DIRECTORY ${testenv}/ DESTINATION tests/ctest/${testenvName})
        set_tests_properties(${NAME} PROPERTIES
            WORKING_DIRECTORY
                ${CMAKE_INSTALL_PREFIX}/tests/ctest/${testenvName})
    endif()
endfunction()
