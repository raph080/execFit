//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/execFit/computationValues.h"

#include "pxr/exec/exec/builtinComputations.h"
#include "pxr/exec/exec/registerSchema.h"
#include "pxr/exec/vdf/context.h"
#include "pxr/exec/vdf/readIterator.h"

#include "pxr/base/tf/staticTokens.h"
#include "pxr/base/tf/token.h"

#include <algorithm>

PXR_NAMESPACE_USING_DIRECTIVE

// FitMuscleAPI: a muscle or border line on a GeomSubset, driven by its
// fit:muscle:activation curves.

TF_DEFINE_PRIVATE_TOKENS(
    _tokens,

    ((activation, "fit:muscle:activation"))
    (computeItem)
    (elementType)
    (indices)
    (segment)
);

static ExecFit_MuscleActivationItem _ComputeItem(const VdfContext &);

EXEC_REGISTER_COMPUTATIONS_FOR_SCHEMA(FitMuscleAPI)
{
    // What FitMuscleActivation lays on the geometry for this subset.
    self.PrimComputation(_tokens->computeItem)
        .Callback(&_ComputeItem)
        .Inputs(
            Attribute(_tokens->activation)
                .Connections<double>(ExecBuiltinComputations->computeValue)
                .InputName(_tokens->activation),
            AttributeValue<int>(_tokens->indices),
            AttributeValue<TfToken>(_tokens->elementType));
}

// Returns the most active connected curve, clamped to 0..1, and the subset's
// elements.
//
static ExecFit_MuscleActivationItem
_ComputeItem(const VdfContext &ctx)
{
    double mostActive = 0.0;
    for (VdfReadIterator<double> it(ctx, _tokens->activation);
            !it.IsAtEnd(); ++it) {
        mostActive = std::max(mostActive, *it);
    }

    ExecFit_MuscleActivationItem item;
    item.activation = static_cast<float>(std::clamp(mostActive, 0.0, 1.0));

    // A segment subset's indices are (curve, segment) pairs: only the curves
    // are kept.
    const TfToken *const elementType =
        ctx.GetInputValuePtr<TfToken>(_tokens->elementType);
    const int stride =
        elementType && *elementType == _tokens->segment ? 2 : 1;

    int position = 0;
    for (VdfReadIterator<int> it(ctx, _tokens->indices);
            !it.IsAtEnd(); ++it, ++position) {
        if (position % stride == 0) {
            item.elements.push_back(*it);
        }
    }
    return item;
}
