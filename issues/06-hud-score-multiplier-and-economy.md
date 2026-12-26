# Issue #6: HUD, Score, Multiplier, and Economy

| Field | Value |
| --- | --- |
| ID | OP2060-06 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `economy`, `hud`, `v1.0` |
| Status | Done |

## Summary

Track run score, base income (`10/s`), and the linear `+0.015x/s` multiplier defined in the design summary, displaying health, score, multiplier, and currency (with the `K` suffix and a placeholder coin-`W` icon) in a clean HUD.

## Acceptance Criteria

- [x] Health starts at `100` and is shown in the top-left corner with a visual bar.
- [x] Starting money is `1000` on a fresh profile.
- [x] Multiplier grows linearly: `1.0 + elapsed_sec * 0.015` (approximately `2x` after `67s`, `10x` after `600s`).
- [x] Income accrues smoothly at `10.0 * multiplier` per second without losing fractional units between frames.
- [x] `format_currency` displays values below `1000` plainly and values `>= 1000` with a `K` suffix (`1000 -> "1K"`, `1500 -> "1.5K"`, `20000 -> "20K"`).

## Technical Notes

- Constants: `STARTING_HEALTH = 100`, `STARTING_MONEY = 1000`, `BASE_INCOME_PER_SEC = 10.0`, `MULTIPLIER_PER_SEC = 0.015`, `SCORE_PER_SEC_BASE = 25.0`.
- Helper: `format_currency(std::int64_t)` in `src/game.cpp`.
- Fractional earnings are buffered in `GameState::income_remainder` and flushed as whole integers into `Profile::money`.

## Definition of Done

- [x] Multiplier maths, income accumulation, and currency formatting verified by `tests/test_game.cpp`.
- [x] HUD stays legible over bright sunset highlights and dark asphalt areas.
