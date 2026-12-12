<p align="center"><img src="Resources/Icon128.png" alt="Curved Beams icon" width="128"></p>

# Curved Beams

A [Satisfactory](https://www.satisfactorygame.com/) mod that adds a **Curve** build mode to every beam, including beams added by other mods. No new building: a curve is a series of vanilla beams laid along a circular arc.

Download it with the [Satisfactory Mod Manager](https://smm.ficsit.app/) or from [ficsit.app](https://ficsit.app/mod/CurvedBeams).

## How to use

1. Select any beam in the Build Gun and switch the build mode to **Curve** (the game's own conveyor build mode, so its name is translated in every language).
   - Scroll wheel: spin the beam around its own axis (15° per notch by default). The whole curve keeps this rotation.
2. **1st click**: place the start. The curve leaves in the direction of the beam.
   - Scroll wheel: segment length (0.5 m to 8 m). Shorter segments give a smoother curve.
3. **2nd click**: lock the end. It snaps like a normal beam (foundation grid, end of another beam, walls).
   - Scroll wheel: angle of both ends, from a straight line to more than a half circle, on either side.
4. **3rd click**: build.

The scroll wheel hint at the bottom of the screen follows these steps: "Change segment length" after the 1st click, "Change arc radius" after the 2nd.

Each segment costs the same as a vanilla beam of its length, so dismantling refunds exactly what you paid. Limits: 500 m and 256 segments per curve.

**Settings** (Mods > Configuration, in the pause menu): the rotation step of the beam, from 1° to 90°.

**Multiplayer:** install the mod on the server and on every client. Windows and Linux dedicated servers are supported. Each player keeps their own rotation step.

## How it works

The mod has no assets and no new buildable. It hooks the vanilla beam hologram (`AFGBeamHologram`) through SML:

| File | Role |
|---|---|
| `Source/CurvedBeams/Public/CurvedBeamBuildMode.h` | Fallback **Curve** build mode descriptor, used only if the game's own one cannot be loaded. |
| `Source/CurvedBeams/Private/CurvedBeamsHooks.cpp` | The hooks: adds the build mode, drives the 3-click placement, computes the arc, spawns one child hologram per extra segment, and spins the beam before placing. |
| `Source/CurvedBeams/Private/CurvedBeamsConfig.cpp` | The settings (rotation step), registered with SML's configuration menu. |
| `Source/CurvedBeams/Private/CurvedBeamsHints.cpp` | Changes the scroll wheel key hint at each step, by replacing the game's localized text while a curve is placed. |
| `Config/AccessTransformers.ini` | Gives the hooks access to the beam's private length and size. |

The arc is tangent to the start direction and passes through the end point. The parent hologram is the first segment; children are the others, so the vanilla construction path builds and charges for every segment.

## Building from source

Requirements: the [SML starter project](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/index.html) (SML 3.12.1 or later) with its Unreal Engine (5.6 CSS) set up as described in the modding docs.

1. Clone this repository into `SatisfactoryModLoader/Mods/CurvedBeams`.
2. Open the starter project in the editor and package **CurvedBeams** with Alpakit.
   - Linux server builds need Epic's cross-compile toolchain (`v25_clang-18.1.0-rockylinux8` for this engine).

## AI usage

This mod was developed with the help of an AI coding assistant (Claude, by Anthropic, via Claude Code). The AI wrote the C++ code following my design; I designed the placement, tested everything in single-player and on a dedicated server, and reported the bugs it then fixed.

## License

[MIT](LICENSE) © 2026 Anlaiko
