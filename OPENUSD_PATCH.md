# The OpenUSD patch

`openusd/openexec-skel.patch` is the only change this project makes to OpenUSD: two adapters in `usdExecImaging`, the
part of OpenUSD that hands Hydra what OpenExec computes.

## Why

OpenExec computes the whole rig with no patch; the tests in `plugin/execFit/testenv/` check it. But in OpenUSD 26.11,
`usdExecImaging` hands Hydra one computed value only: a prim's transform. Rigid parts move (the bar, the camera);
everything else is read from the file. A character needs two more values:

- **The pose**: a `SkelAnimation`'s `translations`, `rotations` and `scales`, which bend the skin.
- **The muscles' activation**: a primvar on the skin, which the material reads.

```mermaid
flowchart LR
    classDef missing fill:none,stroke:#999,stroke-dasharray:5 5,color:#999

    Exec["OpenExec<br/>computes"]
    Xform["Xformable adapter<br/>where an object is"]
    Skel["No adapter<br/>the skeleton's pose"]:::missing
    Gprim["No adapter<br/>the muscles' activation"]:::missing
    Hydra["Hydra<br/>draws"]

    Exec -.-> Skel ~~~ Hydra
    Exec --> Xform --> Hydra
    Exec -.-> Gprim ~~~ Hydra
```

Dashed: computed, but nothing hands it to Hydra.

![The figure at the same frame four times, the bar at its shoulders: standing dark, squatting dark, standing with orange muscles, squatting with orange muscles](docs/images/patch.png)

*The full character (not published), frame 18. Without an adapter, what it brings stays at rest. The bar moves in all
four: it is a rigid prim.*

## What it adds

```mermaid
flowchart LR
    classDef fit fill:#f6a04d,stroke:#b35f00,color:#000

    Exec["OpenExec<br/>computes"]
    Xform["Xformable adapter<br/>where an object is"]
    Skel["SkelAnimation adapter<br/>the skeleton's pose"]:::fit
    Gprim["Gprim adapter<br/>the muscles' activation"]:::fit
    Hydra["Hydra<br/>draws"]

    Exec --> Skel --> Hydra
    Exec --> Xform --> Hydra
    Exec --> Gprim --> Hydra
```

Orange: added by the patch.

| Adapter | On which prims | What it hands Hydra |
|---|---|---|
| SkelAnimation | Every `SkelAnimation` | The computed `translations`, `rotations` and `scales`; UsdSkel skins the mesh as usual |
| Gprim | A shape with a connected primvar | The computed value of each connected primvar |

Neither knows about muscles or about this rig. The rest is wiring: OpenUSD's adapter registry picks them, and
`usdExecImaging` now also links `usdSkel` and `usdSkelImaging`.

## Turning it on and off

    export USDIMAGINGGL_ENGINE_ENABLE_EXEC_SCENE_INDEX=1              # OpenExec in usdview, as in the README's setup
    export USDEXECIMAGING_ENABLE_USDSKEL_ANIMATION_ADAPTER=0          # the character stops moving
    export USDEXECIMAGING_ENABLE_USDGEOM_GPRIM_PRIMVARS_ADAPTER=0     # the muscles stop lighting up

Both adapters are on by default.

## Good to know

- **One version.** Made for OpenUSD `v26.11.1` and applied by the first build (`openusd/CMakeLists.txt`). With an
  OpenUSD of your own, apply it yourself. For another version, set `USD_TAG`, and port it if it no longer applies.
- **Reopen after connecting.** A primvar connected after the scene is open is not picked up.
- **OpenUSD's license**, not this project's: it is a modification of OpenUSD.

## Why a patch

A plugin cannot add an adapter yet: the list is written inside `usdExecImaging` ("This will change in the future",
says OpenUSD's code). The patch goes away when OpenUSD draws these values itself, or lets plugins add adapters; the
two adapters then move into execFit as they are.
