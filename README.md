<div align="center">

# TalktoFit 3D Exercises

680 exercises in 3D, on a male and a female body, with a web player and a Swift player.

[![License](https://img.shields.io/badge/license-noncommercial-1e5a48)](#license)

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

Add this repository as a Swift package. It needs iOS 18. Then add the `data` folder to your app as a folder, so that its structure is kept.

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

## Known limits

- The movements were rebuilt from films taken from one side. Depth is an estimate.
- In about 30 of the exercises, body parts sink into each other by more than 3 cm at some point, mostly where a thigh presses against the chest.
- The feet have no toe joint.
- The muscle colours show which muscles work and roughly how hard. They are not measurements.

This is not medical advice.

## Contribute

Read [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Not for commercial use. Code is under the [PolyForm Noncommercial License 1.0.0](LICENSE). The exercises are under [CC BY-NC-SA 4.0](LICENSE-CONTENT.md).

Made by Cihat, [@cihataykas on X](https://x.com/cihataykas).
