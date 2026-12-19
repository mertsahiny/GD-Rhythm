# GD Rhythm

A Geode mod that adds an osu!mania-inspired **one-lane rhythm chart** to Geometry Dash. It turns recorded replay presses into falling notes while the player still performs every gameplay input manually.

## Implemented

- [x] Geode project scaffold for Windows / Geometry Dash 2.2091
- [x] One note per press, with no snapping, merging, or debounce
- [x] Legacy GDR JSON and MessagePack import
- [x] GDR2 binary import with frame-rate-aware timestamps
- [x] One-lane falling-note overlay
- [x] Manual jump-input judgement: Perfect / Great / Good / Bad / Miss
- [x] Combo, max combo, and accuracy HUD
- [x] Configurable note scroll speed and timing offset
- [x] F6 replay import shortcut
- [x] Portable core tests and GitHub Actions workflow

## How to use

1. Build and install the mod with Geode.
2. Enter a Geometry Dash level.
3. Press **F6** to select a `.gdr`, `.gdr.json`, or `.gdr2` replay.
4. Play the level manually. The mod observes Player 1's normal jump input and judges it against the chart.
5. Adjust **Note scroll speed** and **Timing offset** in the mod settings.

The chart uses the jump input configured in Geometry Dash controls (Space by default). It does not synthesize or replay gameplay inputs.

## Chart rules

- Every recorded jump press becomes exactly one note.
- Releases do not create notes.
- Closely spaced and equal-timestamp presses remain separate.
- No BPM snapping, quantization, merging, or automatic rhythm correction.
- Source timestamps are converted from replay frames using the replay's recorded frame rate.

## Replay formats

- **Legacy GDR:** JSON and MessagePack representations are supported.
- **GDR2:** The binary GDR header, metadata, delta-coded frame inputs, and player streams are parsed.
- Custom per-input extensions are skipped when present; their data is not used by the chart.

## Build

This project uses the Geode SDK and CMake.

1. Install the Geode CLI and SDK for Geometry Dash 2.2091.
2. Set the `GEODE_SDK` environment variable.
3. Build with:

   ```sh
   geode build
   ```

The portable chart-core tests can be built without the Geode SDK:

```sh
cmake -S . -B build -DGD_RHYTHM_TESTS_ONLY=ON -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Fair play

The chart is an assistive timing display. The mod only observes manual Player 1 jump inputs; it does not automate clicks, alter completion records, or represent assisted runs as unassisted performances. The overlay labels the chart as assisted.
