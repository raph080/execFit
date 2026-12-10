//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "pxr/exec/exec/builtinComputations.h"
#include "pxr/exec/execIr/computations.h"
#include "pxr/exec/execUsd/cacheView.h"
#include "pxr/exec/execUsd/request.h"
#include "pxr/exec/execUsd/system.h"
#include "pxr/exec/execUsd/valueKey.h"
#include "pxr/exec/execUsd/valueOverride.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/tf/pyUtils.h"
#include "pxr/base/tf/token.h"
#include "pxr/base/vt/value.h"
#include "pxr/usd/usd/attribute.h"
#include "pxr/usd/usd/stage.h"
#include "pxr/usd/usd/timeCode.h"

#include "pxr/external/boost/python.hpp"

#include <string>
#include <vector>

PXR_NAMESPACE_USING_DIRECTIVE

using namespace pxr_boost::python;

// usdviewFit._usdviewFit: OpenExec's switch compensation for the Pose window;
// OpenExec has no Python API.

// Returns the attributes in \p attributes, all valid and on one stage.
//
static std::vector<UsdAttribute>
_GetAttributes(const list &attributes)
{
    std::vector<UsdAttribute> result;
    for (ssize_t i = 0; i < len(attributes); ++i) {
        const UsdAttribute attribute = extract<UsdAttribute>(attributes[i]);
        if (!attribute ||
            (!result.empty() &&
                attribute.GetStage() != result.front().GetStage())) {
            TfPyThrowRuntimeError("Expected valid attributes of one stage");
        }
        result.push_back(attribute);
    }
    return result;
}

// Returns the matrices OpenExec computes for \p spaces at the system's time.
//
static std::vector<GfMatrix4d>
_ComputeSpaces(ExecUsdSystem &system, const std::vector<UsdAttribute> &spaces)
{
    std::vector<ExecUsdValueKey> valueKeys;
    for (const UsdAttribute &space : spaces) {
        valueKeys.emplace_back(space);
    }

    // The request outlives the cache view that reads from it.
    const ExecUsdRequest request = system.BuildRequest(std::move(valueKeys));
    const ExecUsdCacheView cache = system.Compute(request);

    std::vector<GfMatrix4d> result;
    for (size_t i = 0; i < spaces.size(); ++i) {
        const VtValue value = cache.Get(static_cast<int>(i));
        if (!value.IsHolding<GfMatrix4d>()) {
            TfPyThrowRuntimeError(
                "No matrix computed for <" +
                spaces[i].GetPath().GetString() + ">");
        }
        result.push_back(value.UncheckedGet<GfMatrix4d>());
    }
    return result;
}

// Returns the matrix OpenExec computes for each of \p spaces at \p time.
//
static list
_Spaces(const double time, const list &spaces)
{
    list result;
    const std::vector<UsdAttribute> attributes = _GetAttributes(spaces);
    if (attributes.empty()) {
        return result;
    }

    ExecUsdSystem system(attributes.front().GetStage());
    system.ChangeTime(UsdTimeCode(time));
    for (const GfMatrix4d &space : _ComputeSpaces(system, attributes)) {
        result.append(space);
    }
    return result;
}

// Returns the avars' values that keep \p spaces in place once the switch is
// set, None where unread; authors nothing.
//
static list
_DesiredAvars(
    const double time,
    const UsdAttribute &switchAttribute,
    const std::string &switchValue,
    const list &avars,
    const list &spaces)
{
    list result;
    const std::vector<UsdAttribute> avarAttributes = _GetAttributes(avars);
    const std::vector<UsdAttribute> spaceAttributes = _GetAttributes(spaces);
    if (!switchAttribute || avarAttributes.empty()) {
        return result;
    }

    ExecUsdSystem system(switchAttribute.GetStage());
    system.ChangeTime(UsdTimeCode(time));

    // The pose to keep.
    const std::vector<GfMatrix4d> pose =
        _ComputeSpaces(system, spaceAttributes);

    std::vector<ExecUsdValueKey> valueKeys;
    for (const UsdAttribute &avar : avarAttributes) {
        valueKeys.emplace_back(avar, ExecIrComputations->computeDesiredValue);
    }
    const ExecUsdRequest request = system.BuildRequest(std::move(valueKeys));

    ExecUsdValueOverrideVector overrides;
    overrides.push_back(
        {{switchAttribute, ExecBuiltinComputations->computeValue},
         VtValue(TfToken(switchValue))});
    for (size_t i = 0; i < spaceAttributes.size(); ++i) {
        overrides.push_back(
            {{spaceAttributes[i], ExecIrComputations->explicitDesiredValue},
             VtValue(pose[i])});
    }

    const ExecUsdCacheView cache =
        system.ComputeWithOverrides(request, std::move(overrides));
    for (size_t i = 0; i < avarAttributes.size(); ++i) {
        const VtValue value = cache.Get(static_cast<int>(i));
        if (value.IsHolding<double>()) {
            result.append(value.UncheckedGet<double>());
        }
        else {
            result.append(object());
        }
    }
    return result;
}

PXR_BOOST_PYTHON_MODULE(_usdviewFit)
{
    def("spaces", &_Spaces, (arg("time"), arg("spaces")));
    def(
        "desiredAvars",
        &_DesiredAvars,
        (arg("time"),
         arg("switchAttribute"),
         arg("switchValue"),
         arg("avars"),
         arg("spaces")));
}
