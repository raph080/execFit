//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/execIr/controllerBuilder.h"
#include "pxr/exec/execIr/types.h"

#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/vdf/context.h"

#include "pxr/base/gf/math.h"
#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/rotation.h"
#include "pxr/base/gf/vec3d.h"
#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"

#include <cmath>

PXR_NAMESPACE_USING_DIRECTIVE

// FitIkController: a two-bone IK execIr controller that lays the end bone's
// effector on target:space.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((upperInSpace, "upperIn:space"))
    ((lowerInSpace, "lowerIn:space"))
    ((endInSpace, "endIn:space"))
    ((effectorInSpace, "effectorIn:space"))
    ((targetSpace, "target:space"))
    ((outUpperSpace, "out:upperSpace"))
    ((outLowerSpace, "out:lowerSpace"))
    ((outEndSpace, "out:endSpace"))
);

// A bone shorter than this has no direction: the limb is left as FK poses it.
static const double _epsilon = 1e-9;

// Below this, the cross product of two unit directions means they are parallel.
static const double _parallelEpsilon = 1e-6;

// How far the target's distance is kept from the limb's fully stretched and
// fully folded limits.
static const double _reachMargin = 1e-6;

static ExecIrResult _Compute(const VdfContext &);
static ExecIrResult _Invert(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitIkController)
{
    ExecIrControllerBuilder builder(self, &_Compute, &_Invert);

    // The limb as FK poses it: the hint, and the effector it carries.
    builder.NonInvertibleInputAttribute<GfMatrix4d>(_tokens->upperInSpace);
    builder.NonInvertibleInputAttribute<GfMatrix4d>(_tokens->lowerInSpace);
    builder.NonInvertibleInputAttribute<GfMatrix4d>(_tokens->endInSpace);
    builder.NonInvertibleInputAttribute<GfMatrix4d>(
        _tokens->effectorInSpace);

    builder.InvertibleInputAttribute<GfMatrix4d>(_tokens->targetSpace);

    builder.InvertibleOutputAttribute<GfMatrix4d>(_tokens->outUpperSpace);
    builder.InvertibleOutputAttribute<GfMatrix4d>(_tokens->outLowerSpace);
    builder.InvertibleOutputAttribute<GfMatrix4d>(_tokens->outEndSpace);
}

// Returns the rotation \p rotation about an axis through \p pivot.
//
static GfMatrix4d
_RotateAbout(const GfVec3d &pivot, const GfRotation &rotation)
{
    return GfMatrix4d().SetTranslate(-pivot) *
        GfMatrix4d().SetRotate(rotation) *
        GfMatrix4d().SetTranslate(pivot);
}

// Poses \p upper and \p lower so that \p effector reaches \p target, the elbow
// kept on its FK side.
//
static void
_SolveTwoBoneIk(
    const GfMatrix4d &upper,
    const GfMatrix4d &lower,
    const GfVec3d &effector,
    const GfVec3d &target,
    GfMatrix4d *const outUpper,
    GfMatrix4d *const outLower)
{
    *outUpper = upper;
    *outLower = lower;

    const GfVec3d root = upper.ExtractTranslation();
    const GfVec3d elbow = lower.ExtractTranslation();
    const GfVec3d upperBone = elbow - root;
    const GfVec3d lowerBone = effector - elbow;
    const double upperLength = upperBone.GetLength();
    const double lowerLength = lowerBone.GetLength();
    if (upperLength < _epsilon || lowerLength < _epsilon) {
        return;
    }

    const double distance = GfClamp(
        (target - root).GetLength(),
        std::abs(upperLength - lowerLength) + _reachMargin,
        upperLength + lowerLength - _reachMargin);

    GfVec3d axis = GfCross(upperBone, lowerBone);
    if (axis.GetLength() < _epsilon * upperLength * lowerLength) {
        axis = lower.GetRow3(0);
        if (GfCross(axis, lowerBone).GetLength() <
                _parallelEpsilon * axis.GetLength() * lowerLength) {
            axis = lower.GetRow3(2);
        }
    }
    axis.Normalize();

    // The elbow's inner angle, as it is and as the distance wants it.
    const double currentAngle = std::acos(
        GfClamp(
            GfDot(-upperBone, lowerBone) / (upperLength * lowerLength),
            -1.0,
            1.0));
    const double wantedAngle = std::acos(
        GfClamp(
            (upperLength * upperLength + lowerLength * lowerLength -
                distance * distance) / (2.0 * upperLength * lowerLength),
            -1.0,
            1.0));

    // Turning the lower bone about the axis by an angle opens the angle
    // between the two bones by as much: it closes the elbow's inner angle.
    const GfMatrix4d bend = _RotateAbout(
        elbow,
        GfRotation(axis, GfRadiansToDegrees(currentAngle - wantedAngle)));

    // GfRotation leaves a swing under 0.03 degrees undone: the effector then
    // stops within a few tenths of a millimetre of the target.
    const GfVec3d reached = bend.Transform(effector);
    const GfMatrix4d swing = _RotateAbout(
        root,
        GfRotation(
            (reached - root).GetNormalized(),
            (target - root).GetNormalized()));

    *outUpper = upper * swing;
    *outLower = lower * bend * swing;
}

// Returns the effector's space in the end bone's, as FK poses them.
//
static GfMatrix4d
_GetEffectorInEnd(const VdfContext &ctx)
{
    return ctx.GetInputValue<GfMatrix4d>(_tokens->effectorInSpace) *
        ctx.GetInputValue<GfMatrix4d>(_tokens->endInSpace).GetInverse();
}

// Computes out:upperSpace, out:lowerSpace and out:endSpace.
//
static ExecIrResult
_Compute(const VdfContext &ctx)
{
    const GfMatrix4d &lowerFk =
        ctx.GetInputValue<GfMatrix4d>(_tokens->lowerInSpace);
    const GfMatrix4d &endFk =
        ctx.GetInputValue<GfMatrix4d>(_tokens->endInSpace);

    // The target's place and turn, not its scale: a scaled prop does not
    // scale the hand that holds it.
    const GfMatrix4d target =
        ctx.GetInputValue<GfMatrix4d>(_tokens->targetSpace)
            .RemoveScaleShear();
    GfMatrix4d end = _GetEffectorInEnd(ctx).GetInverse() * target;

    GfMatrix4d upper;
    GfMatrix4d lower;
    _SolveTwoBoneIk(
        ctx.GetInputValue<GfMatrix4d>(_tokens->upperInSpace),
        lowerFk,
        endFk.ExtractTranslation(),
        end.ExtractTranslation(),
        &upper,
        &lower);

    // The end bone stays at the end of the lower bone.
    end.SetTranslateOnly(
        (endFk * lowerFk.GetInverse() * lower).ExtractTranslation());

    return ExecIrResult({
        {_tokens->outUpperSpace, VtValue(upper)},
        {_tokens->outLowerSpace, VtValue(lower)},
        {_tokens->outEndSpace, VtValue(end)}});
}

// Inverse: returns the target that gives the desired limb, the effector as the
// desired end bone carries it.
//
static ExecIrResult
_Invert(const VdfContext &ctx)
{
    return ExecIrResult({
        {_tokens->targetSpace,
         VtValue(
             _GetEffectorInEnd(ctx) *
             ctx.GetInputValue<GfMatrix4d>(_tokens->outEndSpace))}});
}
