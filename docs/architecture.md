# GD Rhythm — Architecture

## Runtime flow

1. F6 opens the Windows replay-file picker.
2. The selected extension routes to the legacy GDR or GDR2 parser.
3. The parser converts frame-based inputs to normalized microsecond timestamps.
4. ChartGenerator emits one note for every selected-player jump press.
5. RhythmOverlay draws the one-lane falling-note chart.
6. PlayLayer::postUpdate advances the chart clock during active gameplay.
7. GJBaseGameLayer::handleButton observes actual Player 1 jump presses and sends them to JudgementEngine.
8. The HUD displays judgement, combo, max combo, and accuracy.

## Replay formats

### Legacy GDR

- JSON and MessagePack are supported.
- Reads framerate, levelInfo.name, and the inputs list.
- Each input uses frame, button, player2, and down.
- Only jump-button press events are charted.

### GDR2

- Reads the GDR magic, version, input tag, replay metadata, death-frame table, and packed input stream.
- Handles delta-encoded frame numbers and separate Player 1 / Player 2 streams.
- Handles platformer button IDs and only charts jump-button presses.
- Skips custom extension payloads rather than interpreting unknown extension data.
- Converts frames to microseconds using the replay's recorded frame rate.

## Timing and judgement

Default judgement windows:

| Judgement | Maximum absolute offset |
| --- | ---: |
| Perfect | 22 ms |
| Great | 45 ms |
| Good | 90 ms |
| Bad | 135 ms |
| Miss | Outside Bad window |

The user can configure scroll speed and timing offset in Geode settings. The jump key is whichever key Geometry Dash currently maps to Player 1's jump action (Space by default).

## Overlay

- One lane with falling notes and a fixed judgement line.
- Notes are drawn only within the visible lane region.
- The overlay displays the loaded chart name, last judgement, combo, max combo, accuracy, and per-judgement counts.
- The overlay caps sprite creation at 20,000 notes to avoid unbounded allocation on unusually large files.

## Tests

The portable core test executable covers:
- One note per press.
- Release filtering.
- Player filtering.
- Stable ordering of equal timestamps.
- Perfect judgement and signed timing offset.
- Miss collection and one-time note judgement.

GitHub Actions runs these tests independently of the Geode SDK.

## Fair-play boundary

GD Rhythm is a visual timing aid. It observes manual gameplay input and never sends gameplay inputs itself. It does not alter completion records or claim assisted play is an unassisted run.
