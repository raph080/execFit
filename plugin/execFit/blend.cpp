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
#include "pxr/base/gf/quatd.h"
#include "pxr/base/gf/rotation.h"
#include "pxr/base/gf/vec3d.h"
#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"

PXR_NAMESPACE_USING_DIRECTIVE

// FitBlend: poses a helper bone with a fraction of its target's rotation in the
// target's parent.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((inRestSpace, "in:restSpace"))
    ((parentInSpace, "parentIn:space"))
    ((parentInRestSpace, "parentIn:restSpace"))
    ((targetInSpace, "targetIn:space"))
    ((targetInRestSpace, "targetIn:restSpace"))
    ((targetParentInSpace, "targetParentIn:space"))
    ((targetParentInRestSpace, "targetParentIn:restSpace"))
    ((inTargetRest, "in:targetRest"))
    ((inInfluence, "in:influence"))
    ((outSpace, "out:space"))
);

static GfMatrix4d _Compute(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitBlend)
{
    self.AttributeExpression(_tokens->outSpace)
        .Callback(&_Compute)
        .Inputs(
            Prim().AttributeValue<GfMatrix4d>(_tokens->inRestSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->parentInSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->parentInRestSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->targetInSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->targetInRestSpace),
            Prim().AttributeValue<GfMatrix4d>(_tokens->targetParentInSpace),
            Prim().AttributeValue<GfMatrix4d>(
                _tokens->targetParentInRestSpace),
            Prim().AttributeValue<GfMatrix3d>(_tokens->inTargetRest),
            Prim().AttributeValue<double>(_tokens->inInfluence));
}

// Returns the rotation of \p matrix, without its scale and shear.
//
static GfMatrix3d
_ExtractRotation(const GfMatrix4d &matrix)
{
    return matrix.RemoveScaleShear().ExtractRotationMatrix();
}

// Returns the helper's world space: on \p parent, turned by \p influence of the
// target's rotation in its parent.
//
static GfMatrix4d
_Blend(
    const GfMatrix4d &rest,
    const GfMatrix4d &parent,
    const GfMatrix4d &target,
    const GfMatrix4d &targetParent,
    const GfMatrix3d &targetRest,
    const double influence)
{
    // The rest pose, carried by the parent.
    const GfMatrix4d carried = rest * parent;

    // The target's own rotation, in its rest frame. The transposes invert:
    // these are rotations.
    const GfMatrix3d own =
        targetRest *
        _ExtractRotation(target) *
        _ExtractRotation(targetParent).GetTranspose() *
        targetRest.GetTranspose();

    // The fraction of it. GfSlerp takes the short way round.
    const GfMatrix3d fraction(
        GfSlerp(
            influence,
            GfQuatd::GetIdentity(),
            own.ExtractRotation().GetQuat()));

    return GfMatrix4d(
        fraction * _ExtractRotation(carried), carried.ExtractTranslation());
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
    return _Blend(
        ctx.GetInputValue<GfMatrix4d>(_tokens->inRestSpace),
        _GetDeformation(
            ctx, _tokens->parentInSpace, _tokens->parentInRestSpace),
        _GetDeformation(
            ctx, _tokens->targetInSpace, _tokens->targetInRestSpace),
        _GetDeformation(
            ctx,
            _tokens->targetParentInSpace,
            _tokens->targetParentInRestSpace),
        ctx.GetInputValue<GfMatrix3d>(_tokens->inTargetRest),
        ctx.GetInputValue<double>(_tokens->inInfluence));
}
