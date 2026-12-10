//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#ifndef PXR_EXEC_EXEC_FIT_COMPUTATION_VALUES_H
#define PXR_EXEC_EXEC_FIT_COMPUTATION_VALUES_H

/// \file
///
/// Values one schema's computation passes to another's; defined only here, as
/// two structs sharing a name crash OpenExec.
///

#include "pxr/pxr.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/tf/token.h"
#include "pxr/base/vt/array.h"

PXR_NAMESPACE_OPEN_SCOPE

/// One joint's posed world space and its Skeleton token, from FitSkelJointAPI
/// to FitSkelAnimation.
///
struct ExecFit_JointSpace
{
    TfToken joint;
    GfMatrix4d space = GfMatrix4d(1.0);

    bool operator==(const ExecFit_JointSpace &rhs) const {
        return joint == rhs.joint && space == rhs.space;
    }

    bool operator!=(const ExecFit_JointSpace &rhs) const {
        return !(*this == rhs);
    }
};

/// A muscle's or border line's activation, 0 to 1, and the elements it covers,
/// from FitMuscleAPI to FitMuscleActivation.
///
struct ExecFit_MuscleActivationItem
{
    float activation = 0.0f;
    VtIntArray elements;

    bool operator==(const ExecFit_MuscleActivationItem &rhs) const {
        return activation == rhs.activation && elements == rhs.elements;
    }

    bool operator!=(const ExecFit_MuscleActivationItem &rhs) const {
        return !(*this == rhs);
    }
};

PXR_NAMESPACE_CLOSE_SCOPE

#endif
