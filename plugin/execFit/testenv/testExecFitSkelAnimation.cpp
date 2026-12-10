//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "testUtils.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/quatf.h"
#include "pxr/base/gf/vec3f.h"
#include "pxr/base/gf/vec3h.h"
#include "pxr/base/tf/token.h"
#include "pxr/base/vt/array.h"
#include "pxr/usd/usd/stage.h"

#include <cmath>

PXR_NAMESPACE_USING_DIRECTIVE

// The precision of a SkelAnimation's float arrays.
static const double _floatTolerance = 1e-6;

// A two-joint skeleton and its SkelAnimation; the joint scopes are listed out
// of skeleton order.
//
static UsdStageRefPtr
_OpenSkelStage()
{
    const UsdStageRefPtr stage = _OpenStage(
        R"usda(
        #usda 1.0

        def IrJointScope "Root" (
            prepend apiSchemas = ["FitSkelJointAPI"]
        ) {
            uniform token fit:skel:joint = "Root"

            def IrJointScope "Child" (
                prepend apiSchemas = ["FitSkelJointAPI"]
            ) {
                uniform token fit:skel:joint = "Root/Child"
            }
        }

        def SkelAnimation "Animation" {
            uniform token[] joints = ["Root", "Root/Child"]
            float3[] translations.connect = </Values.out:translations>
            quatf[] rotations.connect = </Values.out:rotations>
            half3[] scales.connect = </Values.out:scales>
        }

        def FitSkelAnimation "Values" {
            rel in:jointScopes = [</Root/Child>, </Root>]
            token[] in:joints.connect = </Animation.joints>
            float3[] out:translations
            quatf[] out:rotations
            half3[] out:scales
        }
        )usda");

    // The root one unit up; the child two units above it, turned a quarter
    // of a turn about z.
    _Set(stage, "/Root.posed:space", _Translate({0, 1, 0}));
    _Set(
        stage,
        "/Root/Child.posed:space",
        _RotateZ(90) * _Translate({0, 3, 0}));
    return stage;
}

// Verifies that the SkelAnimation of \p stage holds the identity for each of \p
// numJoints joints.
//
static void
_VerifyNeutralPose(const UsdStageRefPtr &stage, const size_t numJoints)
{
    ASSERT_EQ(
        _Compute<VtVec3fArray>(stage, "/Animation.translations"),
        VtVec3fArray(numJoints, GfVec3f(0.0f)));
    ASSERT_EQ(
        _Compute<VtQuatfArray>(stage, "/Animation.rotations"),
        VtQuatfArray(numJoints, GfQuatf::GetIdentity()));
    ASSERT_EQ(
        _Compute<VtVec3hArray>(stage, "/Animation.scales"),
        VtVec3hArray(numJoints, GfVec3h(1.0f)));
}

// The SkelAnimation holds each joint's transform in its parent's, in skeleton
// order.
//
static void
Test_Pose()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenSkelStage();

    const VtVec3fArray translations =
        _Compute<VtVec3fArray>(stage, "/Animation.translations");
    ASSERT_EQ(translations.size(), size_t(2));
    ASSERT_CLOSE(translations[0], GfVec3f(0, 1, 0), _floatTolerance);
    ASSERT_CLOSE(translations[1], GfVec3f(0, 2, 0), _floatTolerance);

    const VtQuatfArray rotations =
        _Compute<VtQuatfArray>(stage, "/Animation.rotations");
    ASSERT_EQ(rotations.size(), size_t(2));
    const float s = std::sqrt(0.5f);
    ASSERT_CLOSE(rotations[0].GetReal(), 1.0f, _floatTolerance);
    ASSERT_CLOSE(rotations[1].GetReal(), s, _floatTolerance);
    ASSERT_CLOSE(
        rotations[1].GetImaginary(), GfVec3f(0, 0, s), _floatTolerance);

    const VtVec3hArray scales =
        _Compute<VtVec3hArray>(stage, "/Animation.scales");
    ASSERT_EQ(scales.size(), size_t(2));
    ASSERT_EQ(scales[0], GfVec3h(1, 1, 1));
    ASSERT_EQ(scales[1], GfVec3h(1, 1, 1));
}

// An unknown, unposed or twice-posed joint gives the neutral pose, with a
// warning.
//
static void
Test_NeutralPose()
{
    _EnsureNoErrors mark;

    // The skeleton has no Root/Child.
    {
        const UsdStageRefPtr stage = _OpenSkelStage();
        _Set(
            stage,
            "/Animation.joints",
            VtTokenArray{TfToken("Root"), TfToken("Root/Other")});
        _VerifyNeutralPose(stage, 2);
    }

    // Nothing poses Root/Other.
    {
        const UsdStageRefPtr stage = _OpenSkelStage();
        _Set(
            stage,
            "/Animation.joints",
            VtTokenArray{
                TfToken("Root"),
                TfToken("Root/Child"),
                TfToken("Root/Other")});
        _VerifyNeutralPose(stage, 3);
    }

    // Both joint scopes pose Root.
    {
        const UsdStageRefPtr stage = _OpenSkelStage();
        _Set(stage, "/Root/Child.fit:skel:joint", TfToken("Root"));
        _VerifyNeutralPose(stage, 2);
    }
}

int
main(int argc, char **argv)
{
    Test_Pose();
    Test_NeutralPose();
}
