# Contributing

Fixes to a movement, a player or the documentation are welcome. For anything bigger, open an issue first.

## Report a movement

Open an issue with the name of the exercise, the body (male or female), the frame number from the player, and what is wrong. A screenshot helps.

## Change a player

The web player and the Swift player read the same files and must show the same thing. If you change how a clip is read, change both, and [docs/FORMAT.md](docs/FORMAT.md).

- `npm run check` must pass.
- The Swift tests must pass, see the [README](README.md#how-it-works).
- Look at a few exercises yourself: `barbell-bench-press` has a bar and a bench, `alternating-hammer-curl` two dumbbells, `treadmill-run` a machine.

## Add an exercise

A new exercise needs a clip for both bodies and an entry in `data/catalog.json`. Only send movements that you made yourself or may share.

Start the title of a pull request with a type, for example `feat: add the Jefferson curl`.
