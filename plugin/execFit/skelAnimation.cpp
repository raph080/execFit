//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/execFit/computationValues.h"

#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/exec/typeRegistry.h"
#include "pxr/exec/vdf/context.h"
#include "pxr/exec/vdf/readIterator.h"
#include "pxr/exec/vdf/readWriteIterator.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/quatf.h"
#include "pxr/base/gf/vec3f.h"
#include "pxr/base/gf/vec3h.h"
#include "pxr/base/tf/diagnostic.h"
#include "pxr/base/tf/registryManager.h"
#include "pxr/base/tf/span.h"
#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"
#include "pxr/base/vt/array.h"
#include "pxr/usd/usdSkel/topology.h"
#include "pxr/usd/usdSkel/utils.h"

#include <unordered_map>
#include <vector>

PXR_NAMESPACE_USING_DIRECTIVE

// FitSkelAnimation: computes a SkelAnimation's translations, rotations and
// scales from its joint scopes.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((inJoints, "in:joints"))
    ((inJointScopes, "in:jointScopes"))
    ((outRotations, "out:rotations"))
    ((outScales, "out:scales"))
    ((outTranslations, "out:translations"))
    (computeJoint)
    (computePose)
    (pose)
);

// Every joint's local transform, in in:joints order, as a SkelAnimation's three
// arrays.
//
struct ExecFit_Pose
{
    VtVec3fArray translations;
    VtQuatfArray rotations;
    VtVec3hArray scales;

    bool operator==(const ExecFit_Pose &rhs) const {
        return translations == rhs.translations &&
            rotations == rhs.rotations &&
            scales == rhs.scales;
    }

    bool operator!=(const ExecFit_Pose &rhs) const {
        return !(*this == rhs);
    }
};

TF_REGISTRY_FUNCTION(ExecTypeRegistry)
{
    ExecTypeRegistry::RegisterType(ExecFit_JointSpace{});
    ExecTypeRegistry::RegisterType(ExecFit_Pose{});
}

static ExecFit_Pose _ComputePose(const VdfContext &);
static void _ComputeTranslations(const VdfContext &);
static void _ComputeRotations(const VdfContext &);
static void _ComputeScales(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitSkelAnimation)
{
    // The three arrays at once.
    self.PrimComputation(_tokens->computePose)
        .Callback(&_ComputePose)
        .Inputs(
            AttributeValue<TfToken>(_tokens->inJoints).Required(),
            Relationship(_tokens->inJointScopes)
                .TargetedObjects<ExecFit_JointSpace>(_tokens->computeJoint)
                .InputName(_tokens->inJointScopes));

    self.AttributeExpression(_tokens->outTranslations)
        .Callback<GfVec3f>(&_ComputeTranslations)
        .Inputs(
            Prim().Computation<ExecFit_Pose>(_tokens->computePose)
                .InputName(_tokens->pose));

    self.AttributeExpression(_tokens->outRotations)
        .Callback<GfQuatf>(&_ComputeRotations)
        .Inputs(
            Prim().Computation<ExecFit_Pose>(_tokens->computePose)
                .InputName(_tokens->pose));

    self.AttributeExpression(_tokens->outScales)
        .Callback<GfVec3h>(&_ComputeScales)
        .Inputs(
            Prim().Computation<ExecFit_Pose>(_tokens->computePose)
                .InputName(_tokens->pose));
}

// Returns the neutral pose, collapsed, with one joint at least: OpenExec cannot
// hand out an empty array.
//
static ExecFit_Pose
_GetNeutralPose(const size_t numJoints)
{
    const size_t size = numJoints > 0 ? numJoints : 1;

    ExecFit_Pose pose;
    pose.translations.assign(size, GfVec3f(0.0f));
    pose.rotations.assign(size, GfQuatf::GetIdentity());
    pose.scales.assign(size, GfVec3h(1.0f));
    return pose;
}

// Returns every joint's local transform in in:joints order, or the neutral pose
// with a warning on a bad joint.
//
static ExecFit_Pose
_ComputePose(const VdfContext &ctx)
{
    // An array attribute's value comes vectorized: its elements in turn.
    VtTokenArray joints;
    for (VdfReadIterator<TfToken> it(ctx, _tokens->inJoints);
            !it.IsAtEnd(); ++it) {
        joints.push_back(*it);
    }
    const size_t numJoints = joints.size();

    std::unordered_map<TfToken, size_t, TfToken::HashFunctor> jointIndices;
    for (size_t i = 0; i < numJoints; ++i) {
        jointIndices.emplace(joints[i], i);
    }

    VtMatrix4dArray spaces(numJoints);
    std::vector<bool> placed(numJoints, false);
    size_t numPlaced = 0;
    for (VdfReadIterator<ExecFit_JointSpace> it(ctx, _tokens->inJointScopes);
            !it.IsAtEnd(); ++it) {
        const ExecFit_JointSpace &jointSpace = *it;
        const auto found = jointIndices.find(jointSpace.joint);
        if (found == jointIndices.end()) {
            TF_WARN(
                "%s: a joint scope poses the joint '%s', which in:joints "
                "does not have",
                ctx.GetNodeDebugName().c_str(),
                jointSpace.joint.GetText());
            return _GetNeutralPose(numJoints);
        }
        if (placed[found->second]) {
            TF_WARN(
                "%s: two joint scopes pose the joint '%s'",
                ctx.GetNodeDebugName().c_str(),
                jointSpace.joint.GetText());
            return _GetNeutralPose(numJoints);
        }
        placed[found->second] = true;
        ++numPlaced;
        spaces[found->second] = jointSpace.space;
    }
    if (numPlaced != numJoints || numJoints == 0) {
        TF_WARN(
            "%s: the joint scopes pose %zu of the %zu joints of in:joints",
            ctx.GetNodeDebugName().c_str(),
            numPlaced,
            numJoints);
        return _GetNeutralPose(numJoints);
    }

    VtMatrix4dArray localSpaces(numJoints);
    ExecFit_Pose pose;
    pose.translations.resize(numJoints);
    pose.rotations.resize(numJoints);
    pose.scales.resize(numJoints);
    if (!UsdSkelComputeJointLocalTransforms(
            UsdSkelTopology(joints),
            TfMakeConstSpan(spaces),
            TfMakeSpan(localSpaces)) ||
        !UsdSkelDecomposeTransforms(
            TfMakeConstSpan(localSpaces),
            TfMakeSpan(pose.translations),
            TfMakeSpan(pose.rotations),
            TfMakeSpan(pose.scales))) {
        TF_WARN(
            "%s: UsdSkel could not turn the joints' spaces into local "
            "transforms",
            ctx.GetNodeDebugName().c_str());
        return _GetNeutralPose(numJoints);
    }
    return pose;
}

// Writes one of the pose's three arrays as an array attribute's value.
//
template <typename T>
static void
_WritePoseArray(const VdfContext &ctx, VtArray<T> ExecFit_Pose::*const array)
{
    const VtArray<T> &values =
        ctx.GetInputValue<ExecFit_Pose>(_tokens->pose).*array;
    VdfReadWriteIterator<T> out =
        VdfReadWriteIterator<T>::Allocate(ctx, values.size());
    for (const T &value : values) {
        *out = value;
        ++out;
    }
}

// Computes out:translations.
//
static void
_ComputeTranslations(const VdfContext &ctx)
{
    _WritePoseArray(ctx, &ExecFit_Pose::translations);
}

// Computes out:rotations.
//
static void
_ComputeRotations(const VdfContext &ctx)
{
    _WritePoseArray(ctx, &ExecFit_Pose::rotations);
}

// Computes out:scales.
//
static void
_ComputeScales(const VdfContext &ctx)
{
    _WritePoseArray(ctx, &ExecFit_Pose::scales);
}
