//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "testUtils.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/usd/usd/stage.h"

PXR_NAMESPACE_USING_DIRECTIVE

// out:space is the target's world transform, or the identity without one;
// OpenExec reads xformOp:transform only.
//
static void
Test_Follow()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenStage(
        R"usda(
        #usda 1.0

        def Xform "Parent" {
            matrix4d xformOp:transform = (
                (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 10, 1) )
            uniform token[] xformOpOrder = ["xformOp:transform"]

            def Xform "Target" {
                matrix4d xformOp:transform = (
                    (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (1, 2, 3, 1) )
                uniform token[] xformOpOrder = ["xformOp:transform"]
            }
        }

        def FitFollow "Follow" {
            rel in:target = </Parent/Target>
            matrix4d out:space
        }

        def FitFollow "NoTarget" {
            matrix4d out:space
        }
        )usda");

    ASSERT_CLOSE(
        _Compute<GfMatrix4d>(stage, "/Follow.out:space"),
        _Translate({1, 2, 13}),
        _tolerance);

    // The target moves: so does out:space.
    _Set(
        stage,
        "/Parent.xformOp:transform",
        GfMatrix4d(1.0).SetTranslate(GfVec3d(0, 5, 0)));
    ASSERT_CLOSE(
        _Compute<GfMatrix4d>(stage, "/Follow.out:space"),
        _Translate({1, 7, 3}),
        _tolerance);

    ASSERT_CLOSE(
        _Compute<GfMatrix4d>(stage, "/NoTarget.out:space"),
        GfMatrix4d(1.0),
        _tolerance);
}

int
main(int argc, char **argv)
{
    Test_Follow();
}
