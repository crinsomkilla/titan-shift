# Where things are

The whole mod is one translation unit: `src/dllmain.cpp` includes the `.inc` files. Comments that say "NOTES 55" refer
to research notes that are not part of this repository; the comment around them says what you need.

## How it gets into the game

- Release: a `dinput8.dll` next to `AOT3.exe` (or `TitanShift.asi` for a mod loader). It passes the one function the
  game wants on to Windows' own `dinput8.dll` (`release.inc`).
- Development: injected with `inject.ps1`.

It hooks a step of the game's character update, so its own work runs on the game's thread every frame. It creates the
Titan as a real game character and drives it with the game's controller, motion, camera and effect systems.

## Files

| File | What it does |
|---|---|
| `dllmain.cpp` | Hooks, spawning and loading a Titan, controls, camera, movement, jumping, transformation, settings |
| `paths.inc` | Where the mod keeps its files |
| `release.inc` | The `dinput8.dll` pass-through |
| `attacks.inc` | Per form: keys, move names and which of the Titan's own animations each plays |
| `hits.inc` | Per move: when and how far it hits |
| `loco.inc` | Per form: idle, walk and run animations |
| `variants.inc` | The extra forms (predecessors and other shifters of a Titan) |
| `scene.inc`, `strike.inc`, `pose.inc` | Camera scene, lightning strike, hand bite |
| `vfx.inc`, `vfx.hlsl`, `vfx_*.h` | The light of the transformation (the `.h` files are compiled shaders) |
| `eff.inc`, `snd.inc` | Starting the game's own effects and sounds |
| `blood.inc` | Damage numbers |
| `corpse.inc` | The Titan body left behind |
| `pad.inc`, `padinput.h` | Controller polling, the four-button Xbox combination and suppression of carried actions |
| `transfer.h`, `actors.inc`, `entry.inc`, `handoff.inc` | Actor identity, delayed actions, Scout and Titan samples, ground placement and control transfer |
| `formload.h`, `formload.inc` | Form readiness, queued shift expiry and asynchronous preload |
| `scout.inc`, `visibility.inc` | Health, earned regeneration and visibility of the parked Scout |
| `recovery.inc` | Returning the Scout to the original team, reusing the hit filter for short exit protection and checking the original actor on each game update |
| `world.inc` | Shared animation bank detection and optional counts of active enemies |
| `moveinput.h`, `attacks.inc` | Key and controller bindings, queued attacks, clip selection and move captions |
| `attackstate.inc`, `attackplay.inc`, `hits.inc` | Per-form attack timings, transitions and controller feedback |
| `combat.h`, `contact.h`, `combat.inc`, `strikegroup.inc` | Move power, limb and torso sweeps, part damage, one-target assistance, nape rules and angle feedback |
| `resilience.h`, `reaction.inc` | Stagger, player resistance, ordinary enemy injuries and pursuit |
| `endurance.h`, `endurance.inc` | Gameplay clock, charges, cooldowns, settings migration and HUD snapshot |
| `queuewatch.h` | Bounded graphics queue registration and submission counts |
| `travel.h`, `travel.inc`, `travelworker.inc` | Loading signals, scoped Windows scheduling and timer requests, F5 comparisons |
| `fx.inc` | Name card and move list |
| `blackwatch.inc` | Changes back if a cutscene or mission change leaves the screen black |
| `hang.inc` | Records where the game froze; falls back to a plain transformation |
| `blur.inc`, `queue.inc`, `play.inc` | Speed blur, frame clock, playing a single animation |

## Sections of `dllmain.cpp`

Search for `// ----` to jump between them: camera, the ears (sound listener), HUD, spawning, preload, native load,
hooking, gates, kill credit, fault guard, virtual controller, attacks, locomotion, models, jumping, frame step,
transformation, panel, test script, screenshots, worker, settings.

## Player source package

The GitHub ZIP uses the `.gitattributes` export list. Players build `TitanShift.vcxproj` with the installed Visual C++ toolset. The project compiles the same C++ source and resources as the release build, with no custom build events. Developer tools and tests stay in the checkout. After changing the package, compare the exported ZIP with the matching checkout using `python test/player_zip.py <source.zip>`. This check also works with a GitHub archive of that revision.

## Test programs (outside the game)

The combat branch has fourteen standalone C++14 tests. From a Visual Studio x64 Developer PowerShell in the repository root, compile each with assertions enabled. The command below writes executables to your temporary directory.

```powershell
foreach ($name in 'combat','contact','endurance','resilience','padinput','moveinput','attackplay','transfer','travel','travelworker','queuewatch','bridge','loader','handoff') {
    $dest = Join-Path $env:TEMP "titan-shift-$name"
    cl.exe /nologo /EHsc /std:c++14 /W3 "test\$name.cpp" "/Fo$dest.obj" "/Fe$dest.exe"
    if ($LASTEXITCODE -ne 0) { throw "Build failed for $name" }
    & "$dest.exe"
    if ($LASTEXITCODE -ne 0) { throw "Test failed for $name" }
}
```

The attack, travel, bridge, loader and handoff tests use synthetic actors, animation nodes, clocks and API stand-ins. They exercise the same included source as the mod. The queue test also stresses concurrent registration from 16 threads. These tests cannot establish the behavior of a particular game build, the presence of a mission event or a real improvement in load times.

### Other development utilities

- `test/uitest.cmd`, then `uitest.exe <picture height> <out folder>`: draws the name card and move list.
- `test/build.cmd` builds `vfxtest.exe`: draws the transformation light on a picture.
- `test/build_sound.cmd` builds `gamesound.exe <pid> <seconds> <out.wav>`: records the sound of one process.

## Research

`research/` has a read-only inspector of the running game and Ghidra scripts. Use them on your own copy of the game,
and do not add their output (decompiled code) to the repository.
