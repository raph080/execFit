//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#ifndef PXR_EXEC_EXEC_FIT_TEST_UTILS_H
#define PXR_EXEC_EXEC_FIT_TEST_UTILS_H

/// \file
///
/// Assertions and OpenExec helpers shared by the execFit tests.
///

#include "pxr/pxr.h"

#include "pxr/exec/execIr/tokens.h"

#include "pxr/exec/execUsd/cacheView.h"
#include "pxr/exec/execUsd/request.h"
#include "pxr/exec/execUsd/system.h"
#include "pxr/exec/execUsd/valueKey.h"

#include "pxr/base/arch/demangle.h"
#include "pxr/base/gf/math.h"
#include "pxr/base/gf/matrix4d.h"
#include "pxr/base/gf/rotation.h"
#include "pxr/base/gf/vec3d.h"
#include "pxr/base/tf/diagnostic.h"
#include "pxr/base/tf/errorMark.h"
#include "pxr/base/tf/preprocessorUtilsLite.h"
#include "pxr/base/tf/stringUtils.h"
#include "pxr/base/vt/value.h"
#include "pxr/usd/sdf/layer.h"
#include "pxr/usd/sdf/path.h"
#include "pxr/usd/usd/attribute.h"
#include "pxr/usd/usd/stage.h"
#include "pxr/usd/usd/timeCode.h"

#include <iostream>
#include <string>
#include <utility>
#include <vector>

PXR_NAMESPACE_USING_DIRECTIVE

#define ASSERT_CLOSE(expr, expected, tolerance)                                \
    [&] {                                                                      \
        auto&& expr_ = expr;                                                   \
        if (!GfIsClose(expr_, expected, tolerance)) {                          \
            std::cout << std::flush;                                           \
            std::cerr << std::flush;                                           \
            TF_FATAL_ERROR(                                                    \
                "Expected " TF_PP_STRINGIZE(expr) " == '%s'; got '%s'",        \
                TfStringify(expected).c_str(),                                 \
                TfStringify(expr_).c_str());                                   \
        }                                                                      \
    }()

#define ASSERT_EQ(expr, expected)                                              \
    [&] {                                                                      \
        auto&& expr_ = expr;                                                   \
        if (expr_ != expected) {                                               \
            std::cout << std::flush;                                           \
            std::cerr << std::flush;                                           \
            TF_FATAL_ERROR(                                                    \
                "Expected " TF_PP_STRINGIZE(expr) " == '%s'; got '%s'",        \
                TfStringify(expected).c_str(),                                 \
                TfStringify(expr_).c_str());                                   \
        }                                                                      \
    }()

// The tolerance for values that only go through a few matrix products.
constexpr double _tolerance = 1e-9;

// Verifies that no error was posted while it was in scope.
//
struct _EnsureNoErrors {
    ~_EnsureNoErrors() {
        TF_VERIFY(mark.IsClean());
    }

    TfErrorMark mark;
};

// Returns a stage that holds the layer written in \p usda.
inline UsdStageRefPtr
_OpenStage(const std::string &usda)
{
    // execIr registers the value type its controllers compute with when it
    // is loaded. Using one of its symbols keeps a linker from dropping it.
    TF_AXIOM(!ExecIrTokens->outSpace.IsEmpty());

    const SdfLayerRefPtr layer = SdfLayer::CreateAnonymous(".usda");
    TF_AXIOM(layer->ImportFromString(usda));
    const UsdStageRefPtr stage = UsdStage::Open(layer);
    TF_AXIOM(stage);
    return stage;
}

// Returns the attribute at \p path, which must exist.
inline UsdAttribute
_GetAttribute(const UsdStageRefPtr &stage, const std::string &path)
{
    const UsdAttribute attribute = stage->GetAttributeAtPath(SdfPath(path));
    TF_AXIOM(attribute);
    return attribute;
}

// Authors \p value on the attribute at \p path.
//
template <typename T>
inline void
_Set(const UsdStageRefPtr &stage, const std::string &path, const T &value)
{
    TF_AXIOM(_GetAttribute(stage, path).Set(value));
}

// Returns the values OpenExec computes for the attributes at \p paths, at \p
// time.
inline std::vector<VtValue>
_Compute(
    const UsdStageRefPtr &stage,
    const std::vector<std::string> &paths,
    const UsdTimeCode time = UsdTimeCode::Default())
{
    std::vector<ExecUsdValueKey> valueKeys;
    for (const std::string &path : paths) {
        valueKeys.emplace_back(_GetAttribute(stage, path));
    }

    ExecUsdSystem execSystem(stage);
    execSystem.ChangeTime(time);
    const ExecUsdRequest request =
        execSystem.BuildRequest(std::move(valueKeys));
    TF_AXIOM(request.IsValid());

    const ExecUsdCacheView cache = execSystem.Compute(request);
    std::vector<VtValue> values;
    for (size_t i = 0; i < paths.size(); ++i) {
        values.push_back(cache.Get(static_cast<int>(i)));
    }
    return values;
}

// Returns the \p T OpenExec computes for the attribute at \p path.
//
template <typename T>
inline T
_Compute(const UsdStageRefPtr &stage, const std::string &path)
{
    const VtValue value = _Compute(stage, {path}).front();
    if (!value.IsHolding<T>()) {
        TF_FATAL_ERROR(
            "Expected <%s> to compute a %s; got a %s",
            path.c_str(),
            ArchGetDemangled<T>().c_str(),
            value.GetTypeName().c_str());
    }
    return value.UncheckedGet<T>();
}

// Returns the translation by \p translation.
inline GfMatrix4d
_Translate(const GfVec3d &translation)
{
    return GfMatrix4d().SetTranslate(translation);
}

// Returns the rotation by \p degrees about the z axis.
inline GfMatrix4d
_RotateZ(const double degrees)
{
    return GfMatrix4d().SetRotate(GfRotation(GfVec3d(0, 0, 1), degrees));
}

// Returns the rotation by \p degrees about the x axis.
inline GfMatrix4d
_RotateX(const double degrees)
{
    return GfMatrix4d().SetRotate(GfRotation(GfVec3d(1, 0, 0), degrees));
}

// Returns the uniform scale by \p scale.
inline GfMatrix4d
_Scale(const double scale)
{
    return GfMatrix4d().SetScale(scale);
}

#endif
