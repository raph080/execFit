//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/execFit/computationValues.h"

#include "pxr/exec/exec/builtinComputations.h"
#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/exec/typeRegistry.h"
#include "pxr/exec/vdf/context.h"
#include "pxr/exec/vdf/readIterator.h"
#include "pxr/exec/vdf/readWriteIterator.h"

#include "pxr/base/tf/registryManager.h"
#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"

#include <algorithm>
#include <vector>

PXR_NAMESPACE_USING_DIRECTIVE

// FitMuscleActivation: lays its FitMuscleAPI subsets' activations on a
// geometry's faces or curves.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((inCounts, "in:counts"))
    ((inItems, "in:items"))
    ((outMuscleActivation, "out:muscleActivation"))
    (computeItem)
);

TF_REGISTRY_FUNCTION(ExecTypeRegistry)
{
    ExecTypeRegistry::RegisterType(ExecFit_MuscleActivationItem{});
}

static void _ComputeMuscleActivation(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitMuscleActivation)
{
    self.AttributeExpression(_tokens->outMuscleActivation)
        .Callback<float>(&_ComputeMuscleActivation)
        .Inputs(
            Prim().Relationship(_tokens->inCounts)
                .TargetedObjects<int>(ExecBuiltinComputations->computeValue)
                .InputName(_tokens->inCounts),
            Prim().Relationship(_tokens->inItems)
                .TargetedObjects<ExecFit_MuscleActivationItem>(
                    _tokens->computeItem)
                .InputName(_tokens->inItems));
}

// Writes each face's or curve's most active covering item, 0 where none covers
// it.
//
static void
_ComputeMuscleActivation(const VdfContext &ctx)
{
    // The counts attribute holds one value per element.
    size_t numElements = 0;
    for (VdfReadIterator<int> it(ctx, _tokens->inCounts);
            !it.IsAtEnd(); ++it) {
        ++numElements;
    }

    // A geometry of no elements gets one value all the same: OpenExec, as of
    // OpenUSD 26.11, cannot hand an array of no elements to the primvar
    // connected to this attribute expression.
    if (numElements == 0) {
        *VdfReadWriteIterator<float>::Allocate(ctx, 1) = 0.0f;
        return;
    }

    std::vector<float> activations(numElements, 0.0f);
    for (VdfReadIterator<ExecFit_MuscleActivationItem> it(
            ctx, _tokens->inItems); !it.IsAtEnd(); ++it) {
        const ExecFit_MuscleActivationItem &item = *it;
        for (const int element : item.elements) {
            // An index the geometry does not have is left out.
            if (element < 0 ||
                static_cast<size_t>(element) >= numElements) {
                continue;
            }
            activations[element] =
                std::max(activations[element], item.activation);
        }
    }

    VdfReadWriteIterator<float> out =
        VdfReadWriteIterator<float>::Allocate(ctx, numElements);
    for (const float activation : activations) {
        *out = activation;
        ++out;
    }
}
