# Unreal slice: notes for whoever continues on Windows

Goal: one short stretch of Ginza that looks real, with one JPN TAXI, by day and on a rainy night. Widen the area only after the owner is happy with this one.

Written on Linux without the engine. What was checked there: `tests/sim_test.cpp` passes; the editor scripts type-check against the UE 5.6 Python stub; the material HLSL compiles; the exported glTF files validate.
**Never yet done: compiling the C++ against real UE headers, running `build_level.py`, looking at the result in Unreal, trying a real DualSense.** Expect to fix API differences first.

## Setting up the PC

`setup.ps1` installs Git, Visual Studio 2026 with the needed parts and the Epic Games Launcher through winget, then clones the project; every part is skipped when present. `.github/workflows/windows.yml` runs it on real Windows. Unreal itself has to be installed by the owner from the launcher (Epic account). `build.ps1 -Step assets` works before Unreal is there.

## Compiler

Epic lists MSVC 14.50.35723 or later as recommended for 5.8 and 14.51 as not supported (14.51 dropped `<hash_map>`, which nvtesslib includes). `build.ps1 -Check` looks for 14.44.35211 to 14.50. Users report that UnrealBuildTool may still look for Visual Studio 2022 when only 2026 is installed; then set Source Code Editor to Visual Studio 2026 in the editor preferences.

`setup.ps1` leaves two toolsets side by side: 14.50.35717 and the newest one (14.52 in December 2026). If the compile log shows that UnrealBuildTool took the newest, pin 14.50 in `BuildConfiguration.xml` (`WindowsPlatform`, `CompilerVersion`).

## Order of work

1. `build.ps1 -Check`, then `-Step assets`, `-Step compile`. Fix compile errors in `Source/TokyoTaxi`.
2. `-Step level`. The log prints `[ginza]` lines; a warning "bounds differ" means the import axes are wrong (see `orientation()`).
3. `-Step tour` drives by itself and saves 12 pictures to `TokyoTaxi/Saved/Shots`, with frame rates in the log. Look at every picture.
4. Tune, in this order: exposure limits and sun (`Moods` in `CityDirector.cpp`), light panel power (`tools/ginza/materials.py`), wet road (`SURFACE`, `NORMAL` in `ginza_materials.py`), glass.

After a change to `ginza_materials.py` or `build_level.py` run `-Step level`; meshes that exist are kept. `-Only name,name` re-imports single meshes after `-Step assets`.

## Conventions

- Slice frame: metres, origin at the centre of the Ginza 4-chome crossing, x along Chuo-dori to the north-east (40.91° east of north), y left, z up. Drive on the left. Unreal: `X = 100x, Y = -100y, Z = 100z`, yaw negated (`GinzaUnits.h`, `pos()` and `yaw()` in `build_level.py`).
- `Sim/*.h` stay free of engine types, in metres and radians, so that `tests/sim_test.cpp` can run anywhere.
- Material slots carry the names from `tools/ginza/materials.py`; the instance is `MI_<name>`. Lamps change through the `Glow` parameter of a dynamic instance (`Ginza::Lamp`, `Ginza::Glow`).
- Emission is in cd/m², lights in lumens, exposure in EV100.
- The pawn moves its box by sweep; there is no Chaos vehicle. Wheels find the road through `ECC_Visibility` against `col_ground`.
- Everything under `Content/Ginza`, `Content/Data`, `Import` is generated. Change the generator, not the asset.

## Speed

On a card below RTX 4070 class: turn off MegaLights shadows for the traffic beams first, then `r.ScreenPercentage 67`, then `r.Lumen.HardwareRayTracing 0`. With power to spare, `r.Lumen.HardwareRayTracing.LightingMode 2` makes the reflections on the wet road sharper.

## Next, after the picture is right

Pedestrians (MetaHuman crowd or City Sample crowd), hailing and passengers on top of the existing meter and door, then the job flow from the Godot version (`game/src/taxi`).
