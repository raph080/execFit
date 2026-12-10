//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "testUtils.h"

#include "pxr/exec/execUsd/cacheView.h"
#include "pxr/exec/execUsd/request.h"
#include "pxr/exec/execUsd/system.h"
#include "pxr/exec/execUsd/valueKey.h"

#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/quatf.h"
#include "pxr/base/gf/vec3f.h"
#include "pxr/base/gf/vec3h.h"
#include "pxr/base/tf/fileUtils.h"
#include "pxr/base/tf/stringUtils.h"
#include "pxr/base/tf/token.h"
#include "pxr/base/vt/array.h"
#include "pxr/usd/usd/attribute.h"
#include "pxr/usd/usd/prim.h"
#include "pxr/usd/usd/primRange.h"
#include "pxr/usd/usd/stage.h"
#include "pxr/usd/usd/timeCode.h"
#include "pxr/usd/usdGeom/gprim.h"
#include "pxr/usd/usdGeom/primvarsAPI.h"
#include "pxr/usd/usdGeom/tokens.h"
#include "pxr/usd/usdSkel/animation.h"

#include <cmath>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

PXR_NAMESPACE_USING_DIRECTIVE

// The precision of a SkelAnimation's float arrays.
static const double _floatTolerance = 1e-5;

// Verifies that \p value holds \p numElements finite values of \p numComponents
// components, and returns it.
//
template <typename T>
static VtArray<T>
_VerifyArray(
    const UsdAttribute &attribute,
    const VtValue &value,
    const size_t numElements)
{
    if (!value.IsHolding<VtArray<T>>()) {
        TF_FATAL_ERROR(
            "<%s> computes a %s",
            attribute.GetPath().GetText(),
            value.GetTypeName().c_str());
    }
    const VtArray<T> array = value.UncheckedGet<VtArray<T>>();
    ASSERT_EQ(array.size(), numElements);
    return array;
}

// Evaluates the shot at \p path at three frames: every joint posed, every
// muscle geometry lit.
//
static void
_VerifyShot(const std::string &path)
{
    _EnsureNoErrors mark;

    std::cout << "Evaluating " << path << std::endl;
    const UsdStageRefPtr stage = UsdStage::Open(path);
    TF_AXIOM(stage);

    // What the renderer reads from the rig.
    std::vector<UsdSkelAnimation> animations;
    std::vector<UsdAttribute> primvars;
    for (const UsdPrim &prim : stage->Traverse()) {
        if (prim.IsA<UsdSkelAnimation>()) {
            animations.emplace_back(prim);
        }
        else if (prim.IsA<UsdGeomGprim>()) {
            const UsdAttribute primvar =
                prim.GetAttribute(TfToken("primvars:muscleActivation"));
            if (primvar && primvar.HasAuthoredConnections()) {
                primvars.push_back(primvar);
            }
        }
    }
    TF_AXIOM(!animations.empty());
    TF_AXIOM(!primvars.empty());

    std::vector<ExecUsdValueKey> valueKeys;
    for (const UsdSkelAnimation &animation : animations) {
        valueKeys.emplace_back(animation.GetTranslationsAttr());
        valueKeys.emplace_back(animation.GetRotationsAttr());
        valueKeys.emplace_back(animation.GetScalesAttr());
    }
    for (const UsdAttribute &primvar : primvars) {
        valueKeys.emplace_back(primvar);
    }

    ExecUsdSystem execSystem(stage);
    const ExecUsdRequest request =
        execSystem.BuildRequest(std::move(valueKeys));
    TF_AXIOM(request.IsValid());

    const double start = stage->GetStartTimeCode();
    const double end = stage->GetEndTimeCode();
    TF_AXIOM(end > start);

    VtQuatfArray firstRotations;
    bool moves = false;
    for (const double time : {start, std::floor((start + end) / 2), end}) {
        execSystem.ChangeTime(UsdTimeCode(time));
        const ExecUsdCacheView cache = execSystem.Compute(request);
        int index = 0;

        for (const UsdSkelAnimation &animation : animations) {
            VtTokenArray joints;
            TF_AXIOM(animation.GetJointsAttr().Get(&joints));
            TF_AXIOM(!joints.empty());

            const VtVec3fArray translations = _VerifyArray<GfVec3f>(
                animation.GetTranslationsAttr(),
                cache.Get(index++),
                joints.size());
            const VtQuatfArray rotations = _VerifyArray<GfQuatf>(
                animation.GetRotationsAttr(),
                cache.Get(index++),
                joints.size());
            const VtVec3hArray scales = _VerifyArray<GfVec3h>(
                animation.GetScalesAttr(),
                cache.Get(index++),
                joints.size());

            for (size_t i = 0; i < joints.size(); ++i) {
                TF_AXIOM(std::isfinite(translations[i].GetLength()));
                ASSERT_CLOSE(rotations[i].GetLength(), 1.0f, _floatTolerance);
                for (int axis = 0; axis < 3; ++axis) {
                    const float scale = scales[i][axis];
                    TF_AXIOM(std::isfinite(scale) && scale > 0.0f);
                }
            }

            // The pose follows the animation.
            if (firstRotations.empty()) {
                firstRotations = rotations;
            }
            else if (&animation == &animations.front() &&
                     rotations != firstRotations) {
                moves = true;
            }
        }

        for (const UsdAttribute &primvar : primvars) {
            const VtValue value = cache.Get(index++);
            TF_AXIOM(value.IsHolding<VtFloatArray>());
            const VtFloatArray activations =
                value.UncheckedGet<VtFloatArray>();
            TF_AXIOM(!activations.empty());
            for (const float activation : activations) {
                TF_AXIOM(activation >= 0.0f && activation <= 1.0f);
            }
        }
    }
    TF_AXIOM(moves);
}

// Verifies that each hand's grip lies on its IK handle while the figure holds
// the bar.
//
static void
_VerifyFigureHolds()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = UsdStage::Open("figure/shot.usda");
    TF_AXIOM(stage);

    const std::string arm =
        "/Figure/Rig/Controls/Hip/Spine_L3/Spine_T12/Spine_T6/Spine_T1/"
        "Clavicle_%s/Scapula_Main_%s/Arm_Upper_%s";
    const std::string grip =
        arm + "/Arm_Lower_%s/Hand_Carpal_%s/Grip_%s.posed:space";

    std::vector<UsdAttribute> switches;
    std::vector<ExecUsdValueKey> valueKeys;
    for (const char *const side : {"L", "R"}) {
        switches.push_back(
            _GetAttribute(
                stage,
                TfStringPrintf((arm + ".avars:switch").c_str(),
                    side, side, side)));
        valueKeys.emplace_back(
            _GetAttribute(
                stage,
                TfStringPrintf(
                    grip.c_str(), side, side, side, side, side, side)));
        valueKeys.emplace_back(
            _GetAttribute(
                stage,
                TfStringPrintf(
                    "/Figure/Rig/Controls/Arm_%s_IK.posed:space", side)));
    }

    ExecUsdSystem execSystem(stage);
    const ExecUsdRequest request =
        execSystem.BuildRequest(std::move(valueKeys));
    TF_AXIOM(request.IsValid());

    // The solver leaves the grip within this of its handle.
    const double reachTolerance = 1e-3;

    // Caught, on the shoulders, at the bottom of the squat, pushed up.
    for (const double time : {0.0, 8.0, 16.0, 24.0, 30.0}) {
        execSystem.ChangeTime(UsdTimeCode(time));
        const ExecUsdCacheView cache = execSystem.Compute(request);
        for (size_t i = 0; i < switches.size(); ++i) {
            TfToken rig;
            TF_AXIOM(switches[i].Get(&rig, UsdTimeCode(time)));
            ASSERT_EQ(rig, TfToken("rig2"));

            const VtValue gripSpace = cache.Get(2 * i);
            const VtValue handleSpace = cache.Get(2 * i + 1);
            TF_AXIOM(gripSpace.IsHolding<GfMatrix4d>());
            TF_AXIOM(handleSpace.IsHolding<GfMatrix4d>());
            ASSERT_CLOSE(
                gripSpace.UncheckedGet<GfMatrix4d>(),
                handleSpace.UncheckedGet<GfMatrix4d>(),
                reachTolerance);
        }
    }
}

// Runs in a copy of examples/; the unpublished figure is checked only if
// present.
//
int
main(int argc, char **argv)
{
    _VerifyShot("leg/shot.usda");
    if (TfIsFile("figure/shot.usda")) {
        _VerifyShot("figure/shot.usda");
        _VerifyFigureHolds();
    }
}
