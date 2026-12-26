# Issue #8: v1.0 Testing and Balance Verification

| Field | Value |
| --- | --- |
| ID | OP2060-08 |
| Type | Testing / QA |
| Priority | Medium |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `testing`, `balance`, `v1.0` |
| Status | Done |

## Summary

Verify all non-trivial v1.0 game logic with a fast, zero-dependency C++20 unit test suite (`tests/test_game.cpp`) covering initial values, jump physics, multiplier/economy maths, hazard damage, chest scaling, currency formatting, and offline persistence.

## Acceptance Criteria

- [x] Initial profile and run state match design summary (`health == 100`, `money == 1000`, `SaloonStart`).
- [x] Short hop clears random car height while remaining beneath billboard bottom.
- [x] Full hold jump rises significantly higher, intersects billboard height, and stays below `CEILING_Y`.
- [x] Multiplier matches `+0.015x/s` (`60s -> 1.90x`, `600s -> 10.0x`) and accumulates income accurately.
- [x] Random car collision deducts `34` HP and `300` money (clamped at `0`) with active invulnerability window.
- [x] Billboard collision deducts `49` HP with zero money penalty.
- [x] Breakdown at `0 HP` awards a tier-scaled chest, preserves money across restart, and updates best score.
- [x] `format_currency` passes edge cases (`0`, `850`, `1000`, `1500`, `20000`).
- [x] `save_profile` / `load_profile` round-trip succeeds and handles missing/corrupt/negative files safely.

## Technical Notes

- File: `tests/test_game.cpp` using standard `<cassert>`.
- Built and executed with `-std=c++20 -Wall -Wextra -Werror` via `mingw32-make test` (Windows) or `make test` (Linux).
- Temporary test save files are removed automatically after the persistence tests complete.

## Definition of Done

- [x] `mingw32-make test` exits with status `0` and prints all tests passing.
- [x] Zero compiler warnings or errors under `-Wall -Wextra -Werror`.
- [x] Temporary test files are cleaned up.
