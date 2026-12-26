# Issue #4: One-Button Variable Jump and Timer Bar

| Field | Value |
| --- | --- |
| ID | OP2060-04 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `gameplay`, `input`, `v1.0` |
| Status | Done |

## Summary

Implement the signature one-button jump mechanic: a brief press performs a low hop that clears random cars while staying beneath billboards, and holding the button boosts the jump higher up to `MAX_JUMP_HOLD_SEC`, displayed live on a timer-based jump bar.

## Acceptance Criteria

- [x] Pressing jump while on the ground launches the car with `JUMP_INITIAL_VEL`.
- [x] Holding jump while ascending reduces effective gravity (`HOLD_GRAVITY`) up to `MAX_JUMP_HOLD_SEC = 0.28f`.
- [x] Releasing jump early or descending switches to standard/fall gravity (`GRAVITY` / `FALL_GRAVITY`).
- [x] A short hop comfortably clears a random car (`38 px` high) without hitting overhead billboards (`y = 225..303`).
- [x] A full-hold jump reaches noticeably higher, can strike an overhead billboard, and never leaves `CEILING_Y`.
- [x] A timer-based **JUMP** bar displays `jump_bar_ratio` (`0.0` to `1.0`) and resets smoothly upon landing.

## Technical Notes

- Constants in `src/game.hpp`: `JUMP_INITIAL_VEL = -540.0f`, `MAX_JUMP_HOLD_SEC = 0.28f`, `HOLD_GRAVITY = 650.0f`, `GRAVITY = 2100.0f`, `FALL_GRAVITY = 2600.0f`, `CEILING_Y = 72.0f`.
- Frame delta `dt` is clamped to `[0.0f, 0.05f]` to keep jump physics deterministic on frame spikes.

## Definition of Done

- [x] Jump height bounds verified by automated tests in `tests/test_game.cpp`.
- [x] Jump bar clearly reflects hold duration during manual play.
- [x] Both keyboard (`SPACE` / `UP`) and pointer/touch controls work identically.
