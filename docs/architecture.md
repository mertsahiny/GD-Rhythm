# GD Rhythm — Architecture

## Current target

- Geometry Dash: 2.2091 (Windows)
- Geode: v6.1.0
- Chart style: osu!mania-inspired vertical scrolling
- Lanes: one
- Input: one configurable key (Space by default)
- Replay formats planned: legacy GDR and GDR2

## Data flow

1. A format-specific parser reads a replay file.
2. The parser converts replay actions into normalized `ReplayEvent` values.
3. `ChartGenerator` converts each selected player's press event into one `ChartNote`.
4. The rhythm clock positions notes relative to the level timeline.
5. The renderer draws notes in the single lane.
6. Manual player input is evaluated by the judgement system and forwarded to normal gameplay input where appropriate.

## Timestamp and note rules

- Normalized timestamps use unsigned microseconds from replay start.
- Every press event becomes a note.
- Release events do not become notes.
- Closely spaced presses remain separate.
- Equal-timestamp presses remain separate.
- No BPM snapping, quantization, merging, or debounce is applied.
- The generator sorts notes chronologically while preserving order for equal timestamps.

## Planned modules

- `macro/GDRLegacyParser`: legacy GDR reader.
- `macro/GDR2Parser`: GDR2 reader.
- `macro/ReplayData`: shared normalized replay structures.
- `chart/ChartGenerator`: replay-event to note conversion.
- `rhythm/RhythmClock`: level-time synchronization.
- `rhythm/Judgement`: hit windows and accuracy.
- `ui/RhythmOverlay`: one-lane note renderer and HUD.
- `gameplay/InputBridge`: manual key input integration.

## Fair-play boundaries

The chart overlay is an assistive display. A chart-assisted run must be identifiable as assisted. The project will not falsify completion records, alter leaderboard submissions, or represent automated playback as a manual performance.
