# Issue #7: Car Breakdown, End-of-Run Chest, and Saloon Restart

| Field | Value |
| --- | --- |
| ID | OP2060-07 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `progression`, `persistence`, `v1.0` |
| Status | Done |

## Summary

Complete the run loop: when health reaches `0`, the car breaks, an end-of-run chest scaled to run length is rolled and added to the player's bank, progress is saved locally to `save.dat`, and a single **START** button restarts the next run from the saloon.

## Acceptance Criteria

- [x] Reaching `0 HP` calls `finish_run(GameState&)`, clamping health to `0` and switching to `GamePhase::Broken`.
- [x] Chest reward tiers scale with `elapsed_sec`: Bronze (`<30s`, `1K–2K`), Silver (`<90s`, `2K–4K`), Gold (`<180s`, `4K–7K`), Neon 2060 (`>=180s`, `7K–12K`).
- [x] Chest money is immediately added to `profile.money` and `profile.best_score` is updated if beaten.
- [x] `save_profile` writes atomically via `save.dat.tmp` and `load_profile` falls back safely to defaults on missing or corrupted files.
- [x] The `CAR BROKEN` overlay shows Score, Best, Time, Multiplier, Chest Reward, and only the single **START** button.
- [x] Restarting resets run stats (health, score, multiplier, speed, hazards) while preserving money and best score.

## Technical Notes

- Functions: `roll_chest_reward`, `finish_run`, `load_profile`, `save_profile` in `src/game.cpp`.
- Save format: plain-text key-value (`money=<n>\nbest_score=<n>\n`).
- Note: boosters are deferred to post-v1.0, so v1.0 chests award currency only.

## Definition of Done

- [x] Breakdown, chest tier scaling, money carry-over, and save/load resilience verified in `tests/test_game.cpp`.
- [x] Overlay displays correctly on `960 x 540` virtual canvas with zero overlapping text.
