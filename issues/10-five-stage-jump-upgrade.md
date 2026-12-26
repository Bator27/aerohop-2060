# Issue #10: Five-Stage Jump Suspension Upgrade

| Field | Value |
| --- | --- |
| ID | OP2060-10 |
| Type | Feature |
| Priority | High |
| Milestone | v1.1 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `shop`, `balance`, `gameplay` |
| Status | Done |

## Summary

Add a balanced 5-level **Jump Suspension** upgrade in the mechanic garage shop so players can extend jump hold duration, height, and airtime without ruining the ability to thread short taps underneath low billboards.

## Acceptance Criteria

- [x] `Profile::jump_level` ranges from `0` to `MAX_JUMP_LEVEL = 5` and persists in `save.dat` with validation and backward compatibility.
- [x] Price curve scales smoothly across 5 tiers: `3K`, `6.5K`, `12K`, `20K`, `32K` (`73.5K` total).
- [x] Scaling favours hold duration, hold lift, and softer descent so a **Level 5 short tap** still passes safely beneath `BILLBOARD_Y_LOW + BILLBOARD_H`.
- [x] A **Level 5 full hold** climbs noticeably higher and stays airborne longer than Level 0 while remaining clamped to `CEILING_Y`.
- [x] Mechanic shop terminal displays both **Double Jump Kit** and **Jump Suspension** cards with a 5-segment progress bar, schematic icon, and `UPGRADE` / `MAXED` button.
- [x] In-run HUD updates the jump bar label (`JMP+N`) once upgraded and adjusts the yellow billboard-threshold tick dynamically.

## Technical Notes

- Files: `src/game.hpp`, `src/game.cpp`, `src/main.cpp`, `tests/test_game.cpp`.
- Balanced jump & surge: `JUMP_INITIAL_VEL = -465`, `GRAVITY = 1650`, `HOLD_GRAVITY = 520`, `FALL_GRAVITY = 1950`, moderate airborne forward surge (`1.08x` at Lv 0 -> `1.20x` at Lv 5), extended hold (`0.26s` -> `0.42s`), and gentler descent (`1950` -> `1600`). A smooth kinematic altitude cap (`MAX_AIR_Y = 180.0f`, `12 px` above `BILLBOARD_Y_HIGH = 192.0f`) prevents ceiling bounces while keeping the hitbox bottom strictly below the billboard top (`>= 212 > 192`).
- Bottom-right HUD telemetry displays live speed in `km/h` (`PIXELS_PER_METRE = 10.0f`: `115 km/h` start -> `331 km/h` max) and distance covered (`m` / `km`).
- Price curve: `3K`, `6.5K`, `12K`, `20K`, `32K` (`73.5K` total).
- Full-size workshop hero car (`356 x 124 px`) displays installed 4-thruster pods and upgraded coilover springs inside the wheel wells.
- NPC traffic randomises independently across 4 vehicle silhouettes (Sedan, Delivery Van, Wedge Sportster, Cyber Pickup) and 6 non-red colour palettes.
- Helpers: `jump_initial_vel`, `jump_max_hold_sec`, `jump_hold_gravity`, `jump_fall_gravity`, `jump_glide_apex_y`, `jump_air_speed_mult`, `current_move_speed`, `current_speed_kmh`, `format_distance`, `npc_dimensions_for_style`, `jump_upgrade_price`, `buy_jump_upgrade`.

## Definition of Done

- [x] Unit tests in `tests/test_game.cpp` verify prices, purchase limits, short-tap safety, full-hold gain, and save resilience.
- [x] `mingw32-make test` and `mingw32-make` build cleanly with zero warnings or errors.
