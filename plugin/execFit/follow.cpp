//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/vdf/context.h"
#include "pxr/exec/vdf/readIterator.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/tf/staticTokens.h"

PXR_NAMESPACE_USING_DIRECTIVE

// FitFollow: a prim's computed world transform, as a rig's space on out:space.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,
    ((inTarget, "in:target"))
    ((outSpace, "out:space"))
    (computeLocalToWorldTransform)
    (targetSpace)
);

static GfMatrix4d _ComputeSpace(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitFollow)
{
    self.AttributeExpression(_tokens->outSpace)
        .Callback(&_ComputeSpace)
        .Inputs(
            Prim().Relationship(_tokens->inTarget)
                .TargetedObjects<GfMatrix4d>(
                    _tokens->computeLocalToWorldTransform)
                .InputName(_tokens->targetSpace));
}

// Returns the target's world transform, or the identity without a target.
//
static GfMatrix4d
_ComputeSpace(const VdfContext &ctx)
{
    const VdfReadIterator<GfMatrix4d> targetSpace(ctx, _tokens->targetSpace);
    return targetSpace.IsAtEnd() ? GfMatrix4d(1.0) : *targetSpace;
}
