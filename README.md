# GD Rhythm

A Geode mod that gives Geometry Dash an osu!mania-inspired, **one-lane rhythm chart** generated from replay files.

The goal is to make click timing readable as falling notes while still letting the player control the level with one key.

## Implemented

- [x] Initial Geode project scaffold
- [x] Normalized replay-event model
- [x] One-lane chart generator (one note per press)
- [x] Timing judgement engine (Perfect / Great / Good / Bad / Miss)
- [x] Nearest-note matching and duplicate-timestamp support

## Planned features

- [ ] Legacy GDR importer
- [ ] GDR2 importer
- [ ] In-game scrolling note renderer and one-lane overlay
- [ ] Music / level-time synchronization
- [ ] Combo and accuracy display
- [ ] Configurable keybind and visual settings
- [ ] Clearly labelled assisted-playback mode, separate from manual runs

## Chart rules

- Every recorded press becomes exactly one note.
- Releases do not create notes.
- Closely spaced clicks are never merged.
- No BPM snapping or automatic rhythm correction.
- Original timestamps are preserved.
- Legacy GDR and GDR2 will use separate parsers that output the same normalized event format.

## Building

This project uses the Geode SDK and CMake.

1. Install the Geode CLI and SDK for your Geometry Dash version.
2. Set the `GEODE_SDK` environment variable as described in the [Geode SDK documentation](https://docs.geode-sdk.org/).
3. Configure and build with the Geode CLI:

   ```sh
   geode build
   ```

The initial target is Windows / Geometry Dash 2.2091 with Geode v6.1.0.

## Project status

The replay-to-chart data model and timing judgement logic are implemented. The mod is **not yet a playable in-game overlay**; replay importing, rendering, and level-time synchronization remain to be done.

See [docs/architecture.md](docs/architecture.md) for the implementation plan.

## Fair play

Chart assistance must be clearly identified. GD Rhythm will not falsify completion records or present automated playback as a manual performance.
