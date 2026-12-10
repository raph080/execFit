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

#include <cmath>

PXR_NAMESPACE_USING_DIRECTIVE

// A helper, its parent and its target, all at the identity until a test authors
// them.
//
static UsdStageRefPtr
_OpenAimStage()
{
    return _OpenStage(
        R"usda(
        #usda 1.0

        def FitAim "Aim" {
            matrix4d out:space
        }
        )usda");
}

static GfMatrix4d
_ComputeAim(const UsdStageRefPtr &stage)
{
    return _Compute<GfMatrix4d>(stage, "/Aim.out:space");
}

// The helper's y axis points at the target's point, and it stays where its
// parent has it.
//
static void
Test_Aim()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenAimStage();
    _Set(stage, "/Aim.in:point", GfVec3d(0, 1, 0));
    _Set(stage, "/Aim.targetIn:space", _Translate({1, 0, 0}));

    // The point is carried to (1, 1, 0).
    const double s = std::sqrt(0.5);
    const GfMatrix4d space = _ComputeAim(stage);
    ASSERT_CLOSE(space.GetRow3(0), GfVec3d(s, -s, 0), _tolerance);
    ASSERT_CLOSE(space.GetRow3(1), GfVec3d(s, s, 0), _tolerance);
    ASSERT_CLOSE(space.GetRow3(2), GfVec3d(0, 0, 1), _tolerance);
    ASSERT_CLOSE(space.ExtractTranslation(), GfVec3d(0), _tolerance);

    // The helper rides its parent.
    _Set(stage, "/Aim.parentIn:space", _Translate({0, 0, 5}));
    _Set(stage, "/Aim.targetIn:space", _Translate({1, 0, 5}));
    ASSERT_CLOSE(
        _ComputeAim(stage).ExtractTranslation(), GfVec3d(0, 0, 5), _tolerance);
    ASSERT_CLOSE(
        _ComputeAim(stage).GetRow3(1), GfVec3d(s, s, 0), _tolerance);
}

// in:stretch reaches the point; in:volume thins the other two axes.
//
static void
Test_Stretch()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenAimStage();
    _Set(stage, "/Aim.in:point", GfVec3d(0, 1, 0));
    _Set(stage, "/Aim.targetIn:space", _Translate({1, 0, 0}));
    _Set(stage, "/Aim.in:stretch", true);
    _Set(stage, "/Aim.in:length", 1.0);

    // The point is sqrt(2) away, for a rest length of 1.
    GfMatrix4d space = _ComputeAim(stage);
    ASSERT_CLOSE(space.GetRow3(1), GfVec3d(1, 1, 0), _tolerance);
    ASSERT_CLOSE(space.GetRow3(0).GetLength(), 1.0, _tolerance);
    ASSERT_CLOSE(space.GetRow3(2).GetLength(), 1.0, _tolerance);

    _Set(stage, "/Aim.in:volume", true);
    const double across = std::sqrt(1.0 / std::sqrt(2.0));
    space = _ComputeAim(stage);
    ASSERT_CLOSE(space.GetRow3(1), GfVec3d(1, 1, 0), _tolerance);
    ASSERT_CLOSE(space.GetRow3(0).GetLength(), across, _tolerance);
    ASSERT_CLOSE(space.GetRow3(2), GfVec3d(0, 0, across), _tolerance);
}

// A point on the helper or a rest length of zero leaves it unstretched.
//
static void
Test_NothingToMeasure()
{
    _EnsureNoErrors mark;

    // The point is on the helper.
    {
        const UsdStageRefPtr stage = _OpenAimStage();
        _Set(stage, "/Aim.in:restSpace", _Translate({1, 2, 3}));
        _Set(stage, "/Aim.in:point", GfVec3d(1, 2, 3));
        _Set(stage, "/Aim.in:stretch", true);
        _Set(stage, "/Aim.in:volume", true);
        ASSERT_CLOSE(_ComputeAim(stage), _Translate({1, 2, 3}), _tolerance);
    }

    // The rest length is zero.
    {
        const UsdStageRefPtr stage = _OpenAimStage();
        _Set(stage, "/Aim.in:point", GfVec3d(0, 2, 0));
        _Set(stage, "/Aim.in:stretch", true);
        _Set(stage, "/Aim.in:volume", true);
        _Set(stage, "/Aim.in:length", 0.0);
        ASSERT_CLOSE(_ComputeAim(stage), GfMatrix4d(1.0), _tolerance);
    }
}

// The helper takes its parent's position and rotation, not its scale.
//
static void
Test_ScaledParent()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenAimStage();
    _Set(stage, "/Aim.in:restSpace", _Translate({1, 0, 0}));
    _Set(stage, "/Aim.parentIn:space", _Scale(2.0));
    _Set(stage, "/Aim.in:point", GfVec3d(2, 5, 0));

    // Carried by its parent to (2, 0, 0), right under the point.
    ASSERT_CLOSE(_ComputeAim(stage), _Translate({2, 0, 0}), _tolerance);
}

int
main(int argc, char **argv)
{
    Test_Aim();
    Test_Stretch();
    Test_NothingToMeasure();
    Test_ScaledParent();
}
