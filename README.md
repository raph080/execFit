# ExecFit

A character rig that lives inside USD. The animation moves a few controls, and **OpenExec**, OpenUSD's computation
engine, works out the rest live. Nothing is baked.

<p align="center"><img src="docs/images/figure-loop.webp" width="400" alt="The full character in the app's look, camera fixed: it squats with a barbell, throws it overhead and catches it, its hands closing on the bar, its muscles working in turn; beside it, anim.usda: only a few keys on Hip and MuscleActivation"></p>

## Where it all started

I am a big fan of OpenUSD. It is always a step ahead, and some of its parts, less covered by the community, deserve a
real focus. That is how I became passionate about Hydra, and more recently OpenExec: both answer, in a clean and generic
way, problems we have been trying to solve for a long time, and serve the answer on a silver platter.

Then came a real use case. I built a training app for my phone with various workout animations, and I needed the
animation data to be as small and simple as possible, as an AI would generate it for me. USD was the perfect candidate,
splitting the data into USD layers (geo, look, rig, anim...). With this flexibility, I could implement an AI feature that
receives a picture of a machine and generates the animation from it.

<p align="center"><img src="docs/images/phones.webp" width="560" alt="The app's camera takes a photo of a cable machine; the training app then plays the cable woodchop, the obliques lighting up as they work"></p>

But AI is not good at writing every key of a complex rig, even as JSON converted to a USD layer afterwards. It is good
at what the literature describes: flexion angles, rotations, how hard a muscle works. So the rig needed an abstraction
at that level, small enough for an AI to animate, and a clean way to map it onto the real rig, live, wherever the file
is opened. That way is OpenExec.

![A prompt, the photo and the exercise's name, goes to an AI; the AI returns anim.json, a key on Leg_Upper_L's rx; a JSON to USD converter writes it as anim.usda; ExecFit, on OpenExec, turns that one key into the rotations Hydra gets: Leg_Upper_L's and those of the glutes, adductors, abductors and hamstrings](docs/images/flow.png)

## What is OpenExec

For years, the Pixar team was very clear: "USD is not an execution or rigging system" (don't go looking for the quote,
it has been updated since ;) ). But times have changed. With OpenUSD's growing success, and its use expanding as never
before, how could OpenUSD gain more dynamic mechanisms while keeping the USD layer as originally designed?

That is how OpenExec was born. Pixar cleverly separated the computation engine from the scene description: OpenExec
reads the composed stage, computes, and returns values. It
[never writes to the stage](https://openusd.org/release/intro_to_openexec.html#what-openexec-is-not). So a process
that wants the computed values asks OpenExec, not USD.

<p align="center"><img src="docs/images/exec-stack.png" width="560" alt="Top, without OpenExec: OpenUSD, the scene, goes straight to Hydra, the rendering. Below, with OpenExec: OpenUSD goes to OpenExec, the computation, which goes to Hydra"></p>

### A simple example

A camera has a `focalLength` and a `horizontalAperture`, and the field of view follows from both. In plain USD, each
attribute is a value of its own: animate the field of view, and the focal length does not move; there is not even a
place to put the link. With OpenExec, a schema registers the link once:

$$\text{focalLength} = \frac{\text{horizontalAperture}}{2 \tan(\text{fov} / 2)}$$

and the file keeps only what the artist animates:

```usda
def InvertibleCamera "MainCamera"
{
    float fov = 39.6
    float horizontalAperture = 36.0
}
```

Update `fov`, and `focalLength` follows. Update `focalLength`, and `fov` follows too, with no cycle between the two.

### Behind the magic: ExecUsd and ExecIr

**ExecUsd** is where OpenExec meets USD. A schema registers its computations once, in C++: which attributes they
read, and what they return. ExecUsd then opens a stage, works out which computations depend on which values, and
computes only what is asked. When a value changes, only what depends on it is computed again.

**ExecIr** sits on top of ExecUsd and adds invertibility. Its controllers link attributes both ways: change an input,
and the result cascades forward to the outputs; ask for an output, and it cascades backwards to the inputs that give
it. There is never a cycle: forward and backwards are two separate computations, and only the inputs are stored in the
file.

ExecIr ships a few schemas to build on. A new kind of controller inherits from `IrController`, and ExecIr inverts it
as one of its own:

<p align="center"><img src="docs/images/exec-inheritance.png" width="700" alt="IrController, forward and back, is inherited by IrFkController, FK, and IrSwitchController, one rig or another. IrXformable, a place in space, is inherited by IrJointScope, a joint and its avars"></p>

> [!NOTE]
> ExecIr is not production ready, and it is simple on purpose: a few solid building blocks, not a full rigging system.

## ExecFit: the missing piece

This repository is a proof of concept: it shows the idea on a simplified version of my asset, a leg!

<p align="center"><img src="docs/images/usdview.webp" width="400" alt="The leg playing in usdview, Leg_Upper selected; the Fit > Pose window beside it shows its avars as sliders, the thigh tipping back in the curl, then the switch to IK and the hip going down in the squat"></p>

`IrJointScope`, `IrFkController` and `IrSwitchController` are a good foundation, but for our use case we had to extend
ExecIr a little further to get the flexibility we needed. This project introduces:

`FitIkController`, `FitFollow`, `FitAim`, `FitBlend`, `FitSkelJointAPI`, `FitSkelAnimation`, `FitMuscleAPI`,
`FitMuscleActivation`.

More info in [EXECFIT.md](docs/EXECFIT.md).

## The journey continues ...

| Page | What |
|---|---|
| [Getting started](docs/GETTING_STARTED.md) | Build, open the leg in usdview, run the tests |
| [How the rig is built](docs/EXECFIT.md) | A shot file by file, the parts, who drives what, where things are |
| [The OpenUSD patch](docs/OPENUSD_PATCH.md) | What OpenUSD 26.11 does not draw yet, and the two adapters that fix it |

## The team behind it

Written with Claude Code (Anthropic). Design and review by Raphael Jouretz.

## License

[MIT](LICENSE). The patch in `openusd/` modifies OpenUSD and stays under OpenUSD's own license.
