//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/vdf/context.h"

#include "pxr/base/gf/matrix3d.h"
#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/rotation.h"
#include "pxr/base/gf/vec3d.h"
#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"

#include <cmath>

PXR_NAMESPACE_USING_DIRECTIVE

// FitAim: poses a helper bone to aim at, and optionally stretch to, a point its
// target carries.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((inRestSpace, "in:restSpace"))
    ((parentInSpace, "parentIn:space"))
    ((parentInRestSpace, "parentIn:restSpace"))
    ((targetInSpace, "targetIn:space"))
    ((targetInRestSpace, "targetIn:restSpace"))
    ((inPoint, "in:point"))
    ((inStretch, "in:stretch"))
    ((inLength, "in:length"))
    ((inVolume, "in:volume"))
    ((inBulge, "in:bulge"))
    ((outSpace, "out:space"))
);

// Below this, a distance or a length counts as zero.
static const double _epsilon = 1e-9;

static GfMatrix4d _Compute(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitAim)
{
    self.AttributeExpression(_tokens->outSpace)
        .Callback(&_Compute)
        .Inputs(
            Prim().AttributeValue<GfMatrix4d>(_tokens->inRestSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->parentInSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->parentInRestSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->targetInSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->targetInRestSpace),
            Prim().AttributeValue<GfVec3d>(_tokens->inPoint),
            Prim().AttributeValue<bool>(_tokens->inStretch),
            Prim().AttributeValue<double>(_tokens->inLength),
            Prim().AttributeValue<bool>(_tokens->inVolume),
            Prim().AttributeValue<double>(_tokens->inBulge));
}

// Returns the rotation of \p matrix, without its scale and shear.
//
static GfMatrix3d
_ExtractRotation(const GfMatrix4d &matrix)
{
    return matrix.RemoveScaleShear().ExtractRotationMatrix();
}

// Returns the helper's world space: on \p parent, its y axis aimed at \p point
// as \p target carries it, optionally stretched.
//
static GfMatrix4d
_Aim(
    const GfMatrix4d &rest,
    const GfMatrix4d &parent,
    const GfMatrix4d &target,
    const GfVec3d &point,
    const bool stretch,
    const double length,
    const bool volume,
    const double bulge)
{
    // The rest pose, carried by the parent.
    const GfMatrix4d carried = rest * parent;
    const GfVec3d position = carried.ExtractTranslation();
    const GfMatrix3d rotation = _ExtractRotation(carried);

    const GfVec3d toPoint = target.Transform(point) - position;
    const double distance = toPoint.GetLength();
    if (distance < _epsilon) {
        return GfMatrix4d(rotation, position);
    }

    GfVec3d scale(1.0);
    if (stretch && length > _epsilon) {
        scale[1] = distance / length;
        if (volume) {
            scale[0] = scale[2] =
                std::sqrt(std::pow(length / distance, bulge));
        }
    }

    // Its y axis, swung toward the point.
    const GfMatrix3d swing(GfRotation(rotation.GetRow(1), toPoint));

    return GfMatrix4d().SetScale(scale) *
        GfMatrix4d(rotation * swing, position);
}

// Returns a bone's world-space deformation from rest to pose, read from the
// named inputs.
//
static GfMatrix4d
_GetDeformation(
    const VdfContext &ctx,
    const TfToken &posedSpace,
    const TfToken &restSpace)
{
    return ctx.GetInputValue<GfMatrix4d>(restSpace).GetInverse() *
        ctx.GetInputValue<GfMatrix4d>(posedSpace);
}

// Computes out:space.
//
static GfMatrix4d
_Compute(const VdfContext &ctx)
{
    return _Aim(
        ctx.GetInputValue<GfMatrix4d>(_tokens->inRestSpace),
        _GetDeformation(
            ctx, _tokens->parentInSpace, _tokens->parentInRestSpace),
        _GetDeformation(
            ctx, _tokens->targetInSpace, _tokens->targetInRestSpace),
        ctx.GetInputValue<GfVec3d>(_tokens->inPoint),
        ctx.GetInputValue<bool>(_tokens->inStretch),
        ctx.GetInputValue<double>(_tokens->inLength),
        ctx.GetInputValue<bool>(_tokens->inVolume),
        ctx.GetInputValue<double>(_tokens->inBulge));
}
