# usdview's Fit > Pose, and _usdviewFit: OpenExec's switch compensation, in C++
# as OpenExec has no Python API.
fit_plugin(usdviewFit
    LIBRARIES
        tf gf vt sdf usd
        exec execUsd execIr

    PYMODULE_FILES
        __init__.py

    PYMODULE_CPPFILES
        compensate.cpp

    RESOURCE_FILES
        plugInfo.json
)

set(testenv ${CMAKE_CURRENT_SOURCE_DIR}/testenv)
set(pythonVersion ${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR})
set(sitePackages
    ${CMAKE_INSTALL_PREFIX}/lib/python${pythonVersion}/site-packages)
fit_register_test(testUsdviewFitCompensate
    COMMAND "${Python3_EXECUTABLE} ${testenv}/testUsdviewFitCompensate.py"
    TESTENV ../../examples
    ENV "PYTHONPATH=${sitePackages}"
)
