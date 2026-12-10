# What OpenExec computes for the prim types: one file per type, named after it
# (FitAim: aim.cpp).
set(PXR_PREFIX pxr/exec)
set(PXR_PACKAGE execFit)

fit_plugin(execFit
    LIBRARIES
        usd usdGeom usdSkel
        vdf ef esf esfUsd exec execUsd execIr

    PRIVATE_HEADERS
        computationValues.h

    CPPFILES
        aim.cpp
        blend.cpp
        follow.cpp
        ikController.cpp
        muscleAPI.cpp
        muscleActivation.cpp
        skelAnimation.cpp
        skelJointAPI.cpp

    RESOURCE_FILES
        plugInfo.json
)

# One test per type, and one that evaluates the examples (the figure only if
# present): ctest --test-dir <build>/fit.

fit_build_test(testExecFitAim
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitAim.cpp
)

fit_register_test(testExecFitAim
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitAim"
)

fit_build_test(testExecFitBlend
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitBlend.cpp
)

fit_register_test(testExecFitBlend
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitBlend"
)

fit_build_test(testExecFitIkController
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitIkController.cpp
)

fit_register_test(testExecFitIkController
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitIkController"
)

fit_build_test(testExecFitMuscleActivation
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitMuscleActivation.cpp
)

fit_register_test(testExecFitMuscleActivation
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitMuscleActivation"
)

fit_build_test(testExecFitFollow
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitFollow.cpp
)

fit_register_test(testExecFitFollow
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitFollow"
)

fit_build_test(testExecFitSkelAnimation
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitSkelAnimation.cpp
)

fit_register_test(testExecFitSkelAnimation
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitSkelAnimation"
)

fit_build_test(testExecFitExamples
    LIBRARIES
        gf tf vt sdf usd usdGeom usdSkel
        exec execUsd execIr

    CPPFILES
        testenv/testExecFitExamples.cpp
)

fit_register_test(testExecFitExamples
    COMMAND "${CMAKE_INSTALL_PREFIX}/tests/testExecFitExamples"
    TESTENV ../../examples
)
