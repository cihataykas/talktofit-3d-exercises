<div align="center">

<img src="docs/images/logo.png" alt="TalktoFit" width="260" />

# TalktoFit 3D Exercises

680 exercises in 3D, on a male and a female body, with a web player and a Swift player.

[![Version](https://img.shields.io/github/v/release/cihataykas/talktofit-3d-exercises?label=version&color=2f6fed)](https://github.com/cihataykas/talktofit-3d-exercises/releases)
[![Release](https://img.shields.io/github/actions/workflow/status/cihataykas/talktofit-3d-exercises/release.yml?branch=main&label=release)](https://github.com/cihataykas/talktofit-3d-exercises/actions/workflows/release.yml)
[![Code: MIT](https://img.shields.io/badge/code-MIT-1e5a48)](LICENSE)
[![Exercises: CC BY-NC-SA 4.0](https://img.shields.io/badge/exercises-CC%20BY--NC--SA%204.0-1e5a48)](LICENSE-CONTENT.md)

<img src="docs/images/demo.gif" alt="The web player: showing one muscle, a mistake and the good form of the bench press, turning the body, changing to the female body, moving through the frames, and opening a squat, a kettlebell swing, a treadmill run and pull ups from the list" width="840" />

</div>

Turn the body, slow it down, look at one muscle, or switch between good form and a common mistake while it moves. There are no videos: every exercise is a small motion file, about 280 KB, drawn live.

These are the exercises of [TalktoFit](https://talktofit.app), a workout app for iPhone.

**Türkçe:** Erkek ve kadın modelde 680 egzersiz, web ve Swift oynatıcılarıyla. Modeli döndürebilir, yavaşlatabilir, tek bir kası gösterebilir, doğru form ile sık yapılan hata arasında geçebilirsin. Video yoktur, her hareket canlı çizilir.

## Run it

You need Node.js 22 or newer.

```bash
npm install
npm run dev
```

The files take about 460 MB.

## Use it on the web

Copy [`web/src/player`](web/src/player) into your project, install `three`, and put the `data` folder on your server.

```ts
import { ExercisePlayer } from './player'

const player = new ExercisePlayer(canvas, { data: '/data' })
await player.load('barbell-bench-press', 'female', [1, 0.4, 0.4])

player.speed = 0.5
player.select(1)                                      // only the first muscle
player.compare({ id: 'flare', region: 'elbow' })        // show a mistake
player.compare({ id: 'flare', region: 'elbow' }, false) // the same view with good form
player.compare(null)                                  // back to the whole body
```

The numbers in `load` are the `share` of each muscle in [`catalog.json`](data/catalog.json).

## Use it in an iPhone app

Add `https://github.com/cihataykas/talktofit-3d-exercises` as a Swift package, from version 1.0.0. It needs iOS 18. Then add the `data` folder to your app as a folder, so that its structure is kept.

```swift
import ExercisePlayer

let library = ExerciseLibrary(folder: Bundle.main.resourceURL!.appending(path: "data"))
let exercises = try library.exercises()

ExercisePlayer(exercises[0], sex: .female, library: library, theme: .dark)
```

`ExercisePlayerView` is the same player for UIKit. [`swift/Example`](swift/Example) is a small app with all exercises: open `Example.xcodeproj` and press Run.

You do not have to ship everything. A clip needs its own file, its rig, its skin and its equipment. [docs/FORMAT.md](docs/FORMAT.md) explains the files.

## How it works

```
data/                        the exercises
web/src/player/              the web player, only needs three.js
web/src/main.ts              the page with the list
swift/Sources/ExercisePlayer the Swift player, only needs RealityKit
swift/Example/               an example app
```

`npm run check` runs the linter, the tests and a production build. The tests play every exercise and every mistake on both bodies. The Swift tests do the same on a Mac, without a simulator:

```bash
xcodebuild test -scheme talktofit-3d-exercises -destination 'platform=macOS,variant=Mac Catalyst' -configuration Release ENABLE_TESTABILITY=YES
```

## Versions

Every pull request that is merged into `main` becomes a version by itself: the **Release** workflow runs all checks, works out the number, and makes a tag and a [GitHub release](https://github.com/cihataykas/talktofit-3d-exercises/releases). The Swift package uses the same number.

The number comes from the title of the pull request: `feat: …` raises the middle number, `feat!: …` the first one, and everything else the last one.

## Known limits

- The movements were rebuilt from films taken from one side. Depth is an estimate.
- In about 30 of the exercises, body parts sink into each other by more than 3 cm at some point, mostly where a thigh presses against the chest.
- The feet have no toe joint.
- The muscle colours show which muscles work and roughly how hard. They are not measurements.

This is not medical advice.

## Contribute

Read [CONTRIBUTING.md](CONTRIBUTING.md).

## License

- **Code**, which is both players, the file format and the tools: [MIT](LICENSE). Use it for anything, also in a commercial product.
- **Exercises**, which is everything in `data` with the body models: [CC BY-NC-SA 4.0](LICENSE-CONTENT.md). Free to use and change with credit, but not for commercial use.

The TalktoFit name and logo are not part of either license.

Made by Cihat, [@cihataykas on X](https://x.com/cihataykas).
