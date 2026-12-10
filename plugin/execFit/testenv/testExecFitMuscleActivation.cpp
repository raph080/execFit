//
// Copyright 2026 Raphael Jouretz
//
// Licensed under the MIT License: see the LICENSE file.
//
#include "pxr/pxr.h"

#include "testUtils.h"

#include "pxr/base/vt/array.h"
#include "pxr/usd/usd/stage.h"

PXR_NAMESPACE_USING_DIRECTIVE

// A skin with two muscles sharing a face, border curves with one line, and a
// geometry with no faces.
//
static UsdStageRefPtr
_OpenMuscleStage()
{
    return _OpenStage(
        R"usda(
        #usda 1.0

        def Scope "Controls" {
            custom double avars:biceps = 0.5
            custom double avars:triceps = 0.25
            custom double avars:deltoid = 0
        }

        def Mesh "Skin" {
            int[] faceVertexCounts = [3, 3, 3, 3]
            float[] primvars:muscleActivation (
                interpolation = "uniform"
            )
            float[] primvars:muscleActivation.connect = [
                </SkinActivation.out:muscleActivation>,
            ]

            def GeomSubset "biceps" (
                prepend apiSchemas = ["FitMuscleAPI"]
            ) {
                uniform token elementType = "face"
                int[] indices = [0, 1]
                double fit:muscle:activation.connect = [
                    </Controls.avars:biceps>,
                ]
            }

            def GeomSubset "triceps" (
                prepend apiSchemas = ["FitMuscleAPI"]
            ) {
                uniform token elementType = "face"
                int[] indices = [1, 2, 7]
                double fit:muscle:activation.connect = [
                    </Controls.avars:triceps>,
                    </Controls.avars:deltoid>,
                ]
            }
        }

        def FitMuscleActivation "SkinActivation" {
            rel in:counts = </Skin.faceVertexCounts>
            rel in:items = [</Skin/triceps>, </Skin/biceps>]
            float[] out:muscleActivation
        }

        def BasisCurves "Borders" {
            int[] curveVertexCounts = [3, 2, 2]
            float[] primvars:muscleActivation (
                interpolation = "uniform"
            )
            float[] primvars:muscleActivation.connect = [
                </BordersActivation.out:muscleActivation>,
            ]

            def GeomSubset "line" (
                prepend apiSchemas = ["FitMuscleAPI"]
            ) {
                uniform token elementType = "segment"
                int[] indices = [0, 0, 0, 1, 2, 0]
                double fit:muscle:activation.connect = [
                    </Controls.avars:biceps>,
                ]
            }
        }

        def FitMuscleActivation "BordersActivation" {
            rel in:counts = </Borders.curveVertexCounts>
            rel in:items = </Borders/line>
            float[] out:muscleActivation
        }

        def Mesh "Bare" {
            int[] faceVertexCounts = []
            float[] primvars:muscleActivation (
                interpolation = "uniform"
            )
            float[] primvars:muscleActivation.connect = [
                </BareActivation.out:muscleActivation>,
            ]
        }

        def FitMuscleActivation "BareActivation" {
            rel in:counts = </Bare.faceVertexCounts>
            float[] out:muscleActivation
        }
        )usda");
}

static VtFloatArray
_ComputeSkin(const UsdStageRefPtr &stage)
{
    return _Compute<VtFloatArray>(stage, "/Skin.primvars:muscleActivation");
}

// Each face holds its most active covering muscle, 0 where none does; a face
// the skin lacks is left out.
//
static void
Test_Faces()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenMuscleStage();
    ASSERT_EQ(_ComputeSkin(stage), VtFloatArray({0.5f, 0.5f, 0.25f, 0.0f}));

    // The triceps takes the most active of its two curves.
    _Set(stage, "/Controls.avars:deltoid", 0.75);
    ASSERT_EQ(_ComputeSkin(stage), VtFloatArray({0.5f, 0.75f, 0.75f, 0.0f}));
}

// An activation is clamped to 0..1.
//
static void
Test_Clamp()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenMuscleStage();
    _Set(stage, "/Controls.avars:biceps", -3.0);
    _Set(stage, "/Controls.avars:deltoid", 3.0);
    ASSERT_EQ(_ComputeSkin(stage), VtFloatArray({0.0f, 1.0f, 1.0f, 0.0f}));
}

// A line's indices are (curve, segment) pairs: its curves are lit.
//
static void
Test_Segments()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenMuscleStage();
    ASSERT_EQ(
        _Compute<VtFloatArray>(stage, "/Borders.primvars:muscleActivation"),
        VtFloatArray({0.5f, 0.0f, 0.5f}));
}

// A geometry without faces still gets one value: OpenExec cannot hand an empty
// array to a primvar.
//
static void
Test_NoElements()
{
    _EnsureNoErrors mark;

    const UsdStageRefPtr stage = _OpenMuscleStage();
    ASSERT_EQ(
        _Compute<VtFloatArray>(stage, "/Bare.primvars:muscleActivation"),
        VtFloatArray({0.0f}));
}

int
main(int argc, char **argv)
{
    Test_Faces();
    Test_Clamp();
    Test_Segments();
    Test_NoElements();
}
