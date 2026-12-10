# How the rig is built

A shot is a few USD files, one job each. The rig is built from two sets of parts: **execIr**'s, used as OpenUSD ships
them, and **Fit**'s, added by this project. An animation writes a few inputs. Everything else is computed.

## A shot, file by file

`shot.usda` holds no prims: it stacks the five other files into one scene.

| File | Job | In `examples/leg/` |
|---|---|---|
| `anim.usda` | The controls' curves | A hamstring curl (FK), then a squat with the ankle on the ground (IK), with no jump between the two |
| `rig.usda` | The rig: controls, controllers, skeleton | The pose from the knee's angle and the hip's height, plain UsdSkel skinning, the activation per face |
| `geo.usda` | The shapes | A leg cut from the full character, from below the buttock to above the ankle; its three muscles as face subsets |
| `look.usda` | The materials | The skin goes from dark to orange with the activation |
| `cam.usda` | The camera's lens | 35 mm. The rig places it |

```mermaid
flowchart LR
    classDef input fill:#7cc4f5,stroke:#2a7fbf,color:#000
    classDef fit fill:#f6a04d,stroke:#b35f00,color:#000

    Anim["anim.usda"]:::input
    Rig["rig.usda"]:::fit
    Geo["geo.usda"]
    Look["look.usda"]
    Cam["cam.usda"]

    Anim -- "controls" --> Rig
    Rig -- "pose" --> Geo
    Rig -- "muscle activation" --> Look
    Rig -- "camera transform" --> Cam
```

Blue: what you animate. Orange: what OpenExec computes. The leg's `rig.usda` is short enough to read, and works as the
full character's does.

## Principles

| | |
|---|---|
| **Controls, not results** | The animator touches a few controls, as on a production rig. No baked poses |
| **Curves, not frames** | The controls are splines stored in the file: a few keys and tangents, not one value per frame |
| **On top of OpenUSD, not instead** | execIr's joints and FK controllers are used as they ship. IK, helper bones and muscles are ours, kept apart, and replaceable one at a time when official ones arrive |
| **Two ways out** | The rig reaches the picture through a `SkelAnimation` (the pose) and one primvar (the muscles). The rest is plain USD |

## What you animate

| Where | What |
|---|---|
| `IrJointScope.avars:*` | Joint angles and positions (FK) |
| An IK handle's `avars:*` | Where a limb's end goes and how it turns (IK): a hand takes its handle's turn. The handle is an `IrJointScope` too: `Leg_IK` in `examples/leg/`, `Arm_L_IK` and the like on the full character |
| `IrJointScope.avars:switch` | `"rig1"` or `"rig2"`, animated, on a limb's root joint: which rig poses the limb. Its `customData` labels say which is which; here rig1 is FK and rig2 IK |
| `FitFollow.in:target` | What an IK handle follows (any Xformable): on the full character, a hand's handle follows a grip of the bar, and sits on it, turned as it, while its avars are 0 |
| `MuscleActivation.avars:*` | How hard each muscle works, 0 to 1 |
| `Cam/Rig/Controls/Camera.avars:*` | The camera: tilt, pan, roll, and where it stands in the world (FK, no switch) |

<p align="center"><img src="docs/images/leg.png" width="400" alt="The leg of examples/leg: on the left curled, the knee folded behind; on the right squatting over its ankle, which stays on the ground"></p>

*`examples/leg/`. Left, frame 18: FK, the knee's curve folds the leg to 110 degrees and the hamstrings work. Right,
frame 56: IK, the hip is 27 cm down while the ankle stays on its handle, at rest on the ground, and the quadriceps is
fully active.*

## The parts

From execIr, as shipped:

| Part | What it does |
|---|---|
| `IrJointScope` | A joint: its avars, its rest, and `posed:space`, where the rig puts it |
| `IrFkController` | Turns a joint's avars into its space |
| `IrSwitchController` | Passes on one of two rigs: here, FK or IK. Its `switch` is connected to a joint's `avars:switch`, as execIr's README has it |

From Fit:

| Part | What it does |
|---|---|
| `FitIkController` | Two-bone IK: poses a limb's two bones and its end bone (a hand, a foot) so that the effector the end bone carries (a grip, a sole) lies on its IK handle, place and turn |
| `FitFollow` | A prim's place in the world, for a rig to follow: an IK handle's parent space. A connection only reads what is authored; this computes it |
| `FitAim` | A helper bone that points at a point carried by another bone, and can stretch to it |
| `FitBlend` | A helper bone that takes a fraction of another bone's rotation |
| `FitSkelJointAPI` | On an `IrJointScope`: makes it a joint of the Skeleton |
| `FitSkelAnimation` | Fills the `SkelAnimation` with every joint's transform |
| `FitMuscleAPI` | On a `GeomSubset`: makes it a muscle |
| `FitMuscleActivation` | Fills `primvars:muscleActivation` with each muscle's activation on its faces |

Only `FitIkController` is an execIr controller: it can be inverted, to find the target that gives a wanted pose. The
others have nothing to invert and are plain prims.

## Switching FK and IK without a jump

FK and IK rarely agree on a pose, so changing `avars:switch` alone makes the limb jump. OpenExec can avoid it: every
controller has an inverse, which turns a wanted pose back into the avars that give it. This is execIr's *switch
compensation*.

| Switching to | What is inverted | What gets keyed |
|---|---|---|
| IK | `FitIkController`, then the handle's `IrFkController` | The IK handle's avars: where the limb's end already is, and how it is turned |
| FK | The joints' `IrFkController`s | The joints' avars: the angles the IK had reached |

In usdview, **Fit > Pose**'s FK and IK buttons do it at the current frame, unless **Keep the pose when switching FK / IK**
is unticked. OpenExec has no Python API as of OpenUSD 26.11, so the plugin calls it through a small C++ module,
`usdviewFit._usdviewFit`.

A joint needs its three rotations as avars for FK to match any IK pose: the leg's knee has `twist` and `side` beside
`bend` for that. An IK handle needs its three rotations too, for IK to match how an FK pose turns the hand.

A rig must pass the IK's three spaces (`out:upperSpace`, `out:lowerSpace`, `out:endSpace`) each through an
`IrSwitchController`. As of OpenUSD 26.11, execIr inverts a controller only when all its outputs have a desired value
(a TODO in its `controllerBuilder.cpp` says this may change): with one of them left unconnected, the IK is not inverted,
no error is reported, and the limb jumps as if the pose were not kept. This is why the leg of `examples/leg/`, which
has no foot, still switches its tip and has a handle that turns.

## Who drives what

The character's rig does two things, each on its own line from left to right.

**The pose.** FK and IK each pose the limb, the switch keeps one of the two.

```mermaid
flowchart LR
    classDef input fill:#7cc4f5,stroke:#2a7fbf,color:#000
    classDef fit fill:#f6a04d,stroke:#b35f00,color:#000

    subgraph Controls["Controls: what you animate"]
        Avars["Joint avars<br/>angles, positions"]:::input
        Handle["IK handle avars<br/>where the end goes, how it turns"]:::input
        Which["avars:switch<br/>rig1 or rig2"]:::input
    end

    subgraph Controllers["Controllers: pose the joints"]
        Fk["IrFkController"]
        Ik["FitIkController<br/>starts from the FK pose"]:::fit
        Switch["IrSwitchController<br/>FK or IK"]
        Helpers["FitAim, FitBlend<br/>helper bones"]:::fit
    end

    subgraph Outputs["Outputs: what the renderer reads"]
        SkelAnim["FitSkelAnimation"]:::fit
        Skel["SkelAnimation<br/>the pose"]
    end

    subgraph Geo["Geo: the shapes"]
        Mesh["Mesh<br/>bent by UsdSkel"]
    end

    Avars --> Fk --> Switch
    Handle --> Ik --> Switch
    Which --> Switch
    Switch --> SkelAnim
    SkelAnim --> Skel --> Mesh
    Switch --> Helpers --> SkelAnim
    Ik ~~~ Helpers
```

**The muscles.** The same groups, in the order the value crosses them: through `Geo` twice, first a muscle's faces,
then the skin.

```mermaid
flowchart LR
    classDef input fill:#7cc4f5,stroke:#2a7fbf,color:#000
    classDef fit fill:#f6a04d,stroke:#b35f00,color:#000

    subgraph Controls["Controls: what you animate"]
        Muscles["Muscle avars<br/>0 to 1"]:::input
    end

    subgraph GeoMuscles["Geo: the muscles"]
        Subset["GeomSubset + FitMuscleAPI<br/>a muscle's faces"]:::fit
    end

    subgraph Outputs["Outputs: what the renderer reads"]
        Act["FitMuscleActivation<br/>one value per face"]:::fit
    end

    subgraph GeoSkin["Geo: the skin"]
        Primvar["primvars:muscleActivation"]
    end

    subgraph Look["Look: the materials"]
        Material["Material<br/>tints the skin"]
    end

    Muscles --> Subset --> Act --> Primvar --> Material
```

Blue: what you animate. Orange: Fit. White: execIr and plain USD.

## Where things are

| Path | What |
|---|---|
| `plugin/fit/schema.usda` | Every kind of rig element and its settings, documented. Start here |
| `plugin/execFit/*.cpp` | What OpenExec computes, one file per kind of rig element (`FitAim`: `aim.cpp`) |
| `plugin/execFit/testenv/` | The tests, one per kind of rig element |
| `plugin/usdviewFit/` | Fit > Pose: the selected joint's avars |
| `openusd/` | How the first build gets OpenUSD, and the patch itself ([OPENUSD_PATCH.md](OPENUSD_PATCH.md)) |
| `examples/leg/` | The leg's shot |
| `docs/images/` | The pictures in these pages, rendered with usdrecord |

## Known pitfalls

| What happens | What to do |
|---|---|
| `usdview --camera` gives a wrong first picture | Open usdview, then choose the camera in the Camera menu |
| usdrecord's first picture is empty | Record at least two frames |
| A camera placed with `xformOp:translate` and `rotateX` shows nothing | Place it with one `xformOp:transform`, as the camera's rig does |
| OpenExec cannot hand an empty array to a connected attribute | Give it at least one value, as the rig does |
| Without a matrix on the camera, everything is dark | usdview's and usdrecord's default light reads the camera's `xformOp:transform` as written, not what the rig computes. `anim.usda` writes the same pose there, next to the avars |
