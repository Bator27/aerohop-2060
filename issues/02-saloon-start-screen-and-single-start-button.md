# Issue #2: Saloon Start Screen and Single Start Button

| Field | Value |
| --- | --- |
| ID | OP2060-02 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `ui`, `v1.0` |
| Status | Done |

## Summary

Keep the v1.0 entry flow minimal: no menu, no mode switch, no avatar selector—just the saloon start screen showing the **AeroHop 2060** title, saved currency, and a single generous **START** button suited for both mouse and touch screens.

## Acceptance Criteria

- [x] Game launches directly into `GamePhase::SaloonStart`.
- [x] Only one interactive button (**START**) is rendered on the start screen.
- [x] Tapping/clicking **START** (or pressing `SPACE`/`ENTER`) transitions immediately to `GamePhase::Running`.
- [x] The touch or click used to press **START** does not trigger an unintended frame-0 jump.
- [x] Touch target size is large enough for comfortable mobile use (`240 x 72` in virtual `960 x 540` coordinates).

## Technical Notes

- Enum: `GamePhase::SaloonStart` in `src/game.hpp`.
- Functions: `start_run(GameState&)`, `player_visual_x(const GameState&)` in `src/game.cpp`; `draw_saloon_building(float)` in `src/main.cpp`.
- Roll-out: the player car starts parked inside the `"2060 AUTO SALOON"` exit bay (`SALOON_PARKED_X = 82.0f`) and smoothly eases out to `CAR_X = 150.0f` over `SALOON_ROLLOUT_SEC = 0.85f` when starting or restarting a run.
- Input guard: `suppress_jump_until_release` in `src/main.cpp`.

## Definition of Done

- [x] Verified on desktop with mouse click, `SPACE`, and `ENTER`.
- [x] Verified that starting a run never causes an accidental initial jump.
- [x] `README.md` control table matches implemented behaviour.
