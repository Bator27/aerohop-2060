# Issue #9: Combo Hazards, Red Player Car, and Pit & Service Shop

| Field | Value |
| --- | --- |
| ID | OP2060-09 |
| Type | Feature |
| Priority | High |
| Milestone | v1.1 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `gameplay`, `visuals`, `shop` |
| Status | Done |

## Summary

Upgrade gameplay tension and early progression: switch the player car to sporty scarlet red (with distinct emerald traffic replacing the crimson obstacle car palette), spawn simultaneous **Random Car + Overhead Billboard** combos and **two-car convoys**, and introduce a petrol-station / service-bay **SHOP** accessible from the menu where players can buy **Double Jump** (`2.5K`).

## Acceptance Criteria

- [x] Player car renders in sporty red while obstacle cars use distinct non-red palettes (amber, emerald, violet).
- [x] Spawner produces simultaneous `RandomCar` + `Billboard` combos (`45%`), single cars (`30%`), and two-car convoys (`25%`).
- [x] Rightmost hazard calculation checks all active hazards so combo spawns never violate `min_gap`.
- [x] Menu screens (`SaloonStart` and `Broken`) display **START** and **SHOP** buttons; `ESC` inside Shop returns without exiting the app.
- [x] Service Shop renders a 2060 petrol-station forecourt (canopy, dual fuel pumps, shuttered service bay, parked red car) and sells **Double Jump** (`DOUBLE_JUMP_PRICE = 2500`).
- [x] Double Jump grants one mid-air boost per jump, resets upon landing, displays a `2X JUMP` HUD pill when owned, and persists offline in `save.dat` with backward compatibility.

## Technical Notes

- Files: `src/game.hpp`, `src/game.cpp`, `src/main.cpp`, `tests/test_game.cpp`.
- Constants: `DOUBLE_JUMP_PRICE = 2500`, `DOUBLE_JUMP_VEL = -470.0f`, `CONVOY_CAR_GAP = 16.0f`, `TRAFFIC_EXTRA_SPEED = 115.0f`, `TRAFFIC_OVERTAKE_SPEED = 135.0f`.
- Billboard height progression: starts higher at `BILLBOARD_Y_HIGH = 192.0f` (`122 px` gap above car roof) and lowers smoothly from score `1500` to `BILLBOARD_Y_LOW = 225.0f` (`89 px` gap, also saved for future Hard Mode).
- Two-way traffic: oncoming cars drive left (`speed + 115`) while slower same-direction cars drive right (`max(120, speed - 135)`) for overtaking.
- Functions: `buy_double_jump(Profile&)`, `current_billboard_y(double)`, `hazard_move_speed(const GameState&, const Hazard&)`, `draw_shop_screen(...)`.

## Definition of Done

- [x] Combo/convoy spawning, Double Jump physics, shop purchase rules, and save compatibility verified in `tests/test_game.cpp`.
- [x] `mingw32-make test` and `mingw32-make` build cleanly with zero warnings or errors.
