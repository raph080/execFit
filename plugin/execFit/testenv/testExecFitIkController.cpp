//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "testUtils.h"

#include "pxr/exec/execIr/computations.h"

#include "pxr/exec/execUsd/cacheView.h"
#include "pxr/exec/execUsd/request.h"
#include "pxr/exec/execUsd/system.h"
#include "pxr/exec/execUsd/valueKey.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/vec3d.h"
#include "pxr/usd/usd/stage.h"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

PXR_NAMESPACE_USING_DIRECTIVE

// The length of each of the limb's two bones.
static const double _boneLength = 0.3;

// The solver's tolerance: GfRotation leaves a swing under 0.03 degrees undone.
static const double _reachTolerance = 1e-3;

// The end bone, in the lower bone's space: at its tip.
//
static GfMatrix4d
_GetEndInLower()
{
    return _Translate({_boneLength, 0, 0});
}

// The effector, in the end bone's space: a grip, off the wrist and turned.
//
static GfMatrix4d
_GetEffectorInEnd()
{
    return _RotateZ(25) * _Translate({0.04, 0.02, 0.01});
}

// A limb along x from the origin, its elbow bent \p bend degrees about z by FK.
//
static UsdStageRefPtr
_OpenIkStage(const double bend)
{
    const UsdStageRefPtr stage = _OpenStage(
        R"usda(
        #usda 1.0

        def FitIkController "IK" {
            matrix4d out:upperSpace
            matrix4d out:lowerSpace
            matrix4d out:endSpace
        }
        )usda");

    const GfMatrix4d lower = _RotateZ(bend) * _Translate({_boneLength, 0, 0});
    const GfMatrix4d end = _GetEndInLower() * lower;
    _Set(stage, "/IK.lowerIn:space", lower);
    _Set(stage, "/IK.endIn:space", end);
    _Set(stage, "/IK.effectorIn:space", _GetEffectorInEnd() * end);
    return stage;
}

// The limb as the controller poses it.
//
struct _Limb {
    GfMatrix4d upper;
    GfMatrix4d lower;
    GfMatrix4d end;
    GfMatrix4d effector;
    GfVec3d root;
    GfVec3d elbow;
    GfVec3d wrist;
};

// Returns the limb posed to lay its effector on \p target.
//
static _Limb
_ComputeLimb(const UsdStageRefPtr &stage, const GfMatrix4d &target)
{
    _Set(stage, "/IK.target:space", target);

    _Limb limb;
    limb.upper = _Compute<GfMatrix4d>(stage, "/IK.out:upperSpace");
    limb.lower = _Compute<GfMatrix4d>(stage, "/IK.out:lowerSpace");
    limb.end = _Compute<GfMatrix4d>(stage, "/IK.out:endSpace");
    limb.effector = _GetEffectorInEnd() * limb.end;
    limb.root = limb.upper.ExtractTranslation();
    limb.elbow = limb.lower.ExtractTranslation();
    limb.wrist = limb.end.ExtractTranslation();
    return limb;
}

// Verifies that the bones of \p limb kept their lengths and are still joined.
//
static void
_VerifyRigid(const _Limb &limb)
{
    ASSERT_CLOSE(limb.root, GfVec3d(0), _tolerance);
    ASSERT_CLOSE(
        limb.elbow,
        (_Translate({_boneLength, 0, 0}) * limb.upper).ExtractTranslation(),
        _tolerance);
    ASSERT_CLOSE(
        limb.wrist,
        (_GetEndInLower() * limb.lower).ExtractTranslation(),
        _tolerance);
    ASSERT_CLOSE((limb.elbow - limb.root).GetLength(), _boneLength, _tolerance);
    ASSERT_CLOSE(
        (limb.wrist - limb.elbow).GetLength(), _boneLength, _tolerance);
}

// The effector lies on any target within reach: its place and its turn.
//
static void
Test_Reach()
{
    _EnsureNoErrors mark;

    const std::vector<GfMatrix4d> targets = {
        _Translate({0.2, 0.3, 0.1}),
        _Translate({-0.4, 0.1, 0.2}),
        _Translate({0.1, -0.1, -0.3}),
        _Translate({0.05, 0, 0}),
        _RotateZ(70) * _Translate({0.2, 0.3, 0.1}),
        _RotateX(-110) * _RotateZ(40) * _Translate({-0.3, 0.2, 0.2}),
    };
    for (const GfMatrix4d &target : targets) {
        const _Limb limb = _ComputeLimb(_OpenIkStage(30), target);
        ASSERT_CLOSE(limb.effector, target, _reachTolerance);
        _VerifyRigid(limb);
    }
}

// The effector follows a target that turns on itself.
//
static void
Test_TurningTarget()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenIkStage(30);
    for (double turn = 0.0; turn <= 360.0; turn += 45.0) {
        const GfMatrix4d target =
            _RotateX(turn) * _Translate({0.25, 0.25, 0.1});
        const _Limb limb = _ComputeLimb(stage, target);
        ASSERT_CLOSE(limb.effector, target, _reachTolerance);
        _VerifyRigid(limb);
    }
}

// The end bone takes the target's turn, not its scale.
//
static void
Test_ScaledTarget()
{
    _EnsureNoErrors mark;

    const GfMatrix4d target = _RotateZ(70) * _Translate({0.2, 0.3, 0.1});
    const _Limb limb = _ComputeLimb(_OpenIkStage(30), _Scale(2) * target);
    ASSERT_CLOSE(limb.effector, target, _reachTolerance);
    _VerifyRigid(limb);
}

// The elbow stays on the side the FK pose put it.
//
static void
Test_ElbowSide()
{
    _EnsureNoErrors mark;

    const GfMatrix4d target = _Translate({0.3, 0.3, 0});
    for (const double bend : {30.0, -30.0}) {
        const _Limb limb = _ComputeLimb(_OpenIkStage(bend), target);
        ASSERT_CLOSE(limb.effector, target, _reachTolerance);

        const GfVec3d side =
            GfCross(limb.elbow - limb.root, limb.wrist - limb.elbow);
        TF_AXIOM(side[2] * bend > 0.0);
    }
}

// A limb that FK left straight bends about the lower bone's flexion axis.
//
static void
Test_StraightLimb()
{
    _EnsureNoErrors mark;

    const GfMatrix4d target = _Translate({0.3, 0, 0.2});
    const _Limb limb = _ComputeLimb(_OpenIkStage(0), target);
    ASSERT_CLOSE(limb.effector, target, _reachTolerance);
    _VerifyRigid(limb);
}

// A target out of reach straightens the limb, and the end bone still turns as
// the target does.
//
static void
Test_OutOfReach()
{
    _EnsureNoErrors mark;

    const GfMatrix4d target = _RotateZ(70) * _Translate({0, 5, 0});
    const _Limb limb = _ComputeLimb(_OpenIkStage(30), target);

    const GfVec3d wanted =
        (_GetEffectorInEnd().GetInverse() * target).ExtractTranslation();
    ASSERT_CLOSE(
        limb.wrist, wanted.GetNormalized() * 2 * _boneLength, _reachTolerance);
    ASSERT_CLOSE(
        limb.effector.ExtractRotationMatrix(),
        target.ExtractRotationMatrix(),
        _tolerance);
    _VerifyRigid(limb);
}

// A limb that is already on its target is left as FK poses it.
//
static void
Test_AlreadyOnTarget()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenIkStage(30);
    const GfMatrix4d lower =
        _Compute<GfMatrix4d>(stage, "/IK.lowerIn:space");
    const GfMatrix4d end = _Compute<GfMatrix4d>(stage, "/IK.endIn:space");

    const _Limb limb = _ComputeLimb(stage, _GetEffectorInEnd() * end);
    ASSERT_CLOSE(limb.upper, GfMatrix4d(1.0), _tolerance);
    ASSERT_CLOSE(limb.lower, lower, _tolerance);
    ASSERT_CLOSE(limb.end, end, _tolerance);
}

// An end bone that is its own effector, a limb's tip, goes on the target.
//
static void
Test_EndIsEffector()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenIkStage(30);
    _Set(
        stage,
        "/IK.effectorIn:space",
        _Compute<GfMatrix4d>(stage, "/IK.endIn:space"));

    const GfMatrix4d target = _RotateZ(70) * _Translate({0.2, 0.3, 0.1});
    const _Limb limb = _ComputeLimb(stage, target);
    ASSERT_CLOSE(limb.end, target, _reachTolerance);
    _VerifyRigid(limb);
}

// Returns the target that inverting the controller gives for the desired \p
// spaces, by attribute path.
//
static GfMatrix4d
_InvertTarget(
    const UsdStageRefPtr &stage,
    const std::vector<std::pair<std::string, GfMatrix4d>> &spaces)
{
    ExecUsdSystem execSystem(stage);
    const ExecUsdRequest request = execSystem.BuildRequest({
        ExecUsdValueKey(
            _GetAttribute(stage, "/IK.target:space"),
            ExecIrComputations->computeDesiredValue),
    });
    TF_AXIOM(request.IsValid());

    ExecUsdValueOverrideVector overrides;
    for (const std::pair<std::string, GfMatrix4d> &space : spaces) {
        overrides.push_back(
            {{_GetAttribute(stage, space.first),
              ExecIrComputations->explicitDesiredValue},
             VtValue(space.second)});
    }
    const ExecUsdCacheView cache =
        execSystem.ComputeWithOverrides(request, std::move(overrides));

    const VtValue inverted = cache.Get(0);
    if (!inverted.IsHolding<GfMatrix4d>()) {
        TF_FATAL_ERROR(
            "Inverting computes a %s", inverted.GetTypeName().c_str());
    }
    return inverted.UncheckedGet<GfMatrix4d>();
}

// Inverting gives back the target of a limb the controller posed.
//
static void
Test_Invert()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenIkStage(30);
    const GfMatrix4d target = _RotateZ(70) * _Translate({0.2, 0.3, 0.1});
    const _Limb desired = _ComputeLimb(stage, target);

    // The target is somewhere else when the limb is inverted.
    _Set(stage, "/IK.target:space", _Translate({0.1, 0, 0}));

    const GfMatrix4d inverted = _InvertTarget(
        stage,
        {{"/IK.out:upperSpace", desired.upper},
         {"/IK.out:lowerSpace", desired.lower},
         {"/IK.out:endSpace", desired.end}});
    ASSERT_CLOSE(inverted, _GetEffectorInEnd() * desired.end, _tolerance);
    ASSERT_CLOSE(inverted, target, _reachTolerance);
}

int
main(int argc, char **argv)
{
    Test_Reach();
    Test_TurningTarget();
    Test_ScaledTarget();
    Test_ElbowSide();
    Test_StraightLimb();
    Test_OutOfReach();
    Test_AlreadyOnTarget();
    Test_EndIsEffector();
    Test_Invert();
}
