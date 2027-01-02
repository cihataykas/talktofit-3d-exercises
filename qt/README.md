# Qt Quick 3D player

The exercises with Qt Quick 3D (Qt 6.8 or newer, tested with 6.12.1 on macOS), ported from the Swift player in [`swift/Sources/ExercisePlayer`](../swift/Sources/ExercisePlayer).

```bash
cmake -S qt -B build/qt -G Ninja -DCMAKE_PREFIX_PATH=~/Qt/6.12.1/macos -DCMAKE_BUILD_TYPE=Release
cmake --build build/qt
build/qt/talktofit-exercises.app/Contents/MacOS/talktofit-exercises
```

The whole `data` folder of this repository is built into the app with the Qt Resource System, as `:/data` (about 300 MB; `BIG_RESOURCES` in `CMakeLists.txt`), so the app runs on its own. `--data <folder>` reads another folder from the disk instead. It starts with the Bodyweight Squat; the list at the top has all 685 exercises, and the field next to it searches their names.

What it does, like the Swift player:

- plays the clip at its frame rate and turns slowly around the body; drag to turn, pinch or scroll to zoom
- paints the working muscles; tap one to show only that one
- a mistake button moves the camera to its place and shows the wrong form with a red mark. A second press shows the good form there in green, a third goes back to the whole body. Machine parts between the camera and the mark fade
- all equipment: props in one or two hands or on a bar track, benches and other things that stand still, machines and their moving parts, cylinders, boxes and balls between two ends, and water
- the floor shadow, male and female, the five themes, and the system's Reduce motion setting on macOS

## Files

| File | Swift | What |
| --- | --- | --- |
| `src/exerciseasset.*` | `ExerciseAsset` | reads clips, rigs and equipment, checks the rig hash |
| `src/exerciseclip.*` | `ExerciseClip`, `ExerciseSurface` | blends poses, skins the body (dual quaternions for the arms), normals, muscle and mistake overlays, props, machine parts, tap hit test |
| `src/exerciseplayer.*` | `ExercisePlayerView` | clock, form blending, camera, auto turn, guides, where each piece of equipment is, fading |
| `src/exercisegeometry.*` | `ExerciseMesh`, `Studio` | `QQuick3DGeometry` for the body, overlays, equipment and the rounded box; textures for the backdrop, floor shadow and fade |
| `shaders/` | | the backdrop and the floor shadow |
| `qml/PlayerView.qml` | | the scene: camera with a 6° field of view, three lights, materials |
| `qml/Main.qml` | `swift/Example` | the window with its controls |

## Comparing with the Swift player

`--capture <folder>` writes every frame as `frame-NNN.png` at 800 × 1200 with a still camera and quits. `--exercise`, `--sex`, `--theme`, `--mistake <id>` with `--good`, and `--frames 0,30,60` choose what. `--screenshot <file>` saves the window with its controls. The Swift example app captures the same when started with `CAPTURE_DIR` (and `CAPTURE_EXERCISE`, `CAPTURE_SEX`, `CAPTURE_THEME`, `CAPTURE_MISTAKE`, `CAPTURE_WRONG=0`). Then:

```bash
TTF_LOOK='{"backdropOnly":true}' talktofit-exercises --capture bg --frames 0
python3 qt/tools/compare_frames.py swift/ qt/ --backdrop bg/frame-000.png --out report/
```

That writes a `metrics.csv` with one row per frame, a `summary.json`, one picture per frame with both players, their difference and their outlines, and a `contact-sheet.png`. With `--also swift-dark/ qt-dark/ bg-dark/frame-000.png` a pixel counts as drawn when it stands out on either backdrop, so light and dark equipment both count.

Outlines on the `softBlue` and `darkest` backdrops together, male, every frame:

| Exercise | Tests | Frames | IoU | Centroid shift |
| --- | --- | --- | --- | --- |
| Bodyweight Squat | body only | 120 | 0.9993 – 0.9998 | ≤ 0.06 px |
| Barbell Bench Press | bar on a track, machine pieces | 108 | 0.9998 – 1.0000 | ≤ 0.01 px |
| Alternating Hammer Curl | a dumbbell in each hand | 156 | 0.9997 – 0.9999 | ≤ 0.02 px |
| Assault Bike | pieces, moving machine parts, shapes | 26 | 0.9995 – 0.9998 | ≤ 0.06 px |
| Arc Trainer | moving and fixed shapes | 33 | 0.9990 – 0.9993 | ≤ 0.10 px |
| Cable Bar Curl | cable machine, moving parts | 96 | 0.9999 | ≤ 0.01 px |
| 2-to-1 Landing | box that stands still | 138 | 0.9995 – 0.9999 | ≤ 0.02 px |
| Freestyle Swim | water, lane lines | 57 | 0.9961 – 0.9965 | ≤ 0.06 px |
| Arc Trainer, Knees cave in | mistake with fading parts | 33 | 0.9994 – 0.9996 | ≤ 0.06 px |
| Arc Trainer, Hanging on the handles | mistake | 33 | 0.9981 – 0.9995 | ≤ 0.08 px |

The shape, the pose of every frame, the equipment and the camera are the same. The colours are close but not equal (PSNR 25 – 37 dB):

- RealityKit's lights are in lux and it adds its own environment light. Here `brightness = lux × 0.0007`, a grey ambient of 0.3 and ACES tonemapping were fitted to the Swift frames, and equipment gets a small constant glow (0.01) for the environment's reflections. A procedural sky as a light probe did not match better.
- RealityKit blends see-through things in linear light, Qt Quick 3D in sRGB. The floor shadow corrects its opacity in `shaders/shadow.frag`. The muscle paint uses 0.55 instead of 0.8, the mistake mark 0.7 (red) and 0.5 (green), and the water 0.35 of a whiter blue instead of 0.32, all fitted.
- The backdrop is drawn without tonemapping (`shaders/backdrop.frag`), as RealityKit does.

`TTF_LOOK` overrides these numbers: `lightScale`, `ambient`, `tonemap` (`aces`, `linear`, `filmic`, `hejl`, `none`), `emissiveScale`, `muscleOpacity`, `guideOpacity`, `equipmentGlow`, `equipmentLift`, `waterOpacity`, `waterWhite`. For example `TTF_LOOK='{"lightScale":0.0008,"tonemap":"linear"}'`.
