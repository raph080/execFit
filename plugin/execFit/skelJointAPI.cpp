//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/execFit/computationValues.h"

#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/vdf/context.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"

PXR_NAMESPACE_USING_DIRECTIVE

// FitSkelJointAPI: an IrJointScope as the Skeleton joint that fit:skel:joint
// names.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((joint, "fit:skel:joint"))
    ((posedSpace, "posed:space"))
    (computeJoint)
);

static ExecFit_JointSpace _ComputeJoint(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitSkelJointAPI)
{
    // What FitSkelAnimation places in the SkelAnimation for this joint.
    self.PrimComputation(_tokens->computeJoint)
        .Callback(&_ComputeJoint)
        .Inputs(
            AttributeValue<TfToken>(_tokens->joint).Required(),
            AttributeValue<GfMatrix4d>(_tokens->posedSpace).Required());
}

// Returns which joint this is and its posed space.
//
static ExecFit_JointSpace
_ComputeJoint(const VdfContext &ctx)
{
    return ExecFit_JointSpace{
        ctx.GetInputValue<TfToken>(_tokens->joint),
        ctx.GetInputValue<GfMatrix4d>(_tokens->posedSpace)};
}
