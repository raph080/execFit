//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "testUtils.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/vec3d.h"
#include "pxr/usd/usd/stage.h"

PXR_NAMESPACE_USING_DIRECTIVE

// A helper, its parent, its target and the target's parent, all at the identity
// until a test authors them.
//
static UsdStageRefPtr
_OpenBlendStage()
{
    return _OpenStage(
        R"usda(
        #usda 1.0

        def FitBlend "Blend" {
            matrix4d out:space
        }
        )usda");
}

static GfMatrix4d
_ComputeBlend(const UsdStageRefPtr &stage)
{
    return _Compute<GfMatrix4d>(stage, "/Blend.out:space");
}

// The helper takes the fraction in:influence of the target's rotation.
//
static void
Test_Influence()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenBlendStage();
    _Set(stage, "/Blend.targetIn:space", _RotateZ(90));

    _Set(stage, "/Blend.in:influence", 0.0);
    ASSERT_CLOSE(_ComputeBlend(stage), GfMatrix4d(1.0), _tolerance);

    _Set(stage, "/Blend.in:influence", 0.5);
    ASSERT_CLOSE(_ComputeBlend(stage), _RotateZ(45), _tolerance);

    _Set(stage, "/Blend.in:influence", 1.0);
    ASSERT_CLOSE(_ComputeBlend(stage), _RotateZ(90), _tolerance);
}

// The rotation is the target's in its parent, and the helper rides its own
// parent.
//
static void
Test_Parents()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenBlendStage();
    _Set(stage, "/Blend.in:influence", 0.5);
    _Set(stage, "/Blend.targetIn:space", _RotateZ(90));
    _Set(stage, "/Blend.targetParentIn:space", _RotateZ(30));

    // The target turned by 60 degrees in its parent.
    ASSERT_CLOSE(_ComputeBlend(stage), _RotateZ(30), _tolerance);

    _Set(stage, "/Blend.parentIn:space", _Translate({0, 2, 0}));
    ASSERT_CLOSE(
        _ComputeBlend(stage),
        _RotateZ(30) * _Translate({0, 2, 0}),
        _tolerance);
}

// Scaled bones give the same rotation as unscaled ones.
//
static void
Test_ScaledBones()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenBlendStage();
    _Set(stage, "/Blend.in:influence", 0.5);
    _Set(stage, "/Blend.targetIn:space", _Scale(3.0) * _RotateZ(90));
    _Set(stage, "/Blend.targetParentIn:space", _Scale(3.0));
    _Set(stage, "/Blend.parentIn:space", _Scale(2.0));

    ASSERT_CLOSE(_ComputeBlend(stage), _RotateZ(45), _tolerance);
}

int
main(int argc, char **argv)
{
    Test_Influence();
    Test_Parents();
    Test_ScaledBones();
}
