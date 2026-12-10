# Getting started

Needs macOS or Linux, git, a C++17 compiler, CMake 3.24+ and Python 3.10 to 3.13.

## 1. Build and install

    python3 -m venv .venv
    source .venv/bin/activate
    python -m pip install PySide6 PyOpenGL Jinja2 numpy
    mkdir build && cd build
    cmake .. -DCMAKE_INSTALL_PREFIX=$PWD/install
    cmake --build . --target install

The first build downloads OpenUSD, patches it and builds it: 30 minutes to an hour. After that, only the plugins are
rebuilt. Everything lands in `build/install`.

## 2. Set up the terminal

In each new terminal, from `build/`:

    export PATH="$PWD/install/bin:$PATH"
    export PYTHONPATH="$(echo $PWD/install/lib/python*/site-packages):$PYTHONPATH"
    export PXR_PLUGINPATH_NAME="$PWD/install/lib/usd:$PXR_PLUGINPATH_NAME"
    export USDIMAGINGGL_ENGINE_ENABLE_EXEC_SCENE_INDEX=1

## 3. Open the leg

    usdview ../examples/leg/shot.usda

<p align="center"><img src="docs/images/usdview.webp" width="400" alt="The leg playing in usdview, Leg_Upper selected; the Fit > Pose window shows its avars as sliders, the thigh tipping back in the curl, then the switch to IK and the hip going down in the squat"></p>

**Fit > Pose** shows the avars of the joint selected in the prim browser (an IK handle is a joint too), at the current
frame. Moving a slider, or picking FK or IK, poses it in usdview's session layer, never in its files; ↺ Clear edits gives
the file's values back. With **Keep the pose when switching FK / IK** ticked, OpenExec inverts the rig for the other
rig's avars, so the limb does not jump.

**File > Save Overrides As** writes those edits to a file of their own, which opens the scene with them.

## 4. Run the tests (optional)

    ctest --test-dir fit --output-on-failure

## With your own OpenUSD

It must be 26.11 or later, with `openusd/openexec-skel.patch` applied ([OPENUSD_PATCH.md](OPENUSD_PATCH.md) says why).

| Step | Change |
|---|---|
| 1 | Add `-DBUILD_PATCHED_OPENUSD=OFF -DOPENUSD_DIR=<OpenUSD>` to the first `cmake`: only the plugins are built |
| 2 | Also add `<OpenUSD>/bin` to `PATH`, and the folder that holds its `pxr` to `PYTHONPATH` (`<OpenUSD>/lib/pythonX.Y/site-packages` by default) |
