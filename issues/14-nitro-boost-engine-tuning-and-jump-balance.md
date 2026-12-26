# Issue #14: Nitro Boost, Engine Tuning, and Base Jump Nerf

| Field | Value |
| --- | --- |
| ID | OP2060-14 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `shop`, `balance`, `audio`, `gameplay` |
| Status | Done |

## Summary

Further tighten the base (Level 0) jump distance, prevent unfair slow-crawl same-direction two-car convoys, and add two high-tier shop upgrades: a single-run **Nitro Boost x5** pack and a 5-stage **Engine Tuning** upgrade trading higher game speed for substantially more score and income.

## Acceptance Criteria

- [x] Base (Lv 0) jump nerfed (`JUMP_INITIAL_VEL = -472`, `MAX_JUMP_HOLD_SEC = 0.42s`, `HOLD_GRAVITY = 520`, `FALL_GRAVITY = 1760`) while keeping the raised sky barrier (`MAX_AIR_Y = 164`).
- [x] Same-direction 2-car convoys only spawn once `g.speed >= MIN_SAME_DIR_CONVOY_SPEED` (`440 px/s`).
- [x] **Nitro Boost x5 (`100K`, max `1` pack in inventory):** grants `5` uses for the next single run (`SHIFT`, `N`, Right-Click, or clickable HUD button), `1.42x` speed burst, `2.0x` score/income, plasma invulnerability shield during boost, twin afterburner flames, and dedicated `SfxId::NitroBoost`.
- [x] **Engine Tuning (5 levels: `60K / 110K / 180K / 270K / 400K`):** scales speed (`+6%/lv`, up to `1.30x`), score (`+25%/lv`, up to `2.25x`), and income (`+10%/lv`, up to `1.50x`), with highlighted engine louvers and twin exhaust pipes on the workshop hero car.
- [x] All 6 shop upgrade cards fit cleanly inside the right Service Terminal above `BACK TO ROAD`.
- [x] `engine_level` and `nitro_pack` persist in `save.dat`.

## Definition of Done

- [x] Unit tests verify Engine Tuning scaling/prices, Nitro 1-pack/5-charge/shield/multiplier rules, both oncoming and same-direction Lv 0 convoy clearances, and all 17 procedural audio sounds.
- [x] `mingw32-make test` and `mingw32-make` build cleanly with zero warnings or errors.
