# Issue #5: City Hazards: Random Cars and Billboards

| Field | Value |
| --- | --- |
| ID | OP2060-05 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `hazards`, `city`, `v1.0` |
| Status | Done |

## Summary

Add the two v1.0 City hazards defined in the design summary: incoming random cars on the road (costing health and money) and overhead billboards (costing exactly `49` health, including when the player holds jump too long).

## Acceptance Criteria

- [x] Random cars spawn on the road (`65%` weight) and deduct `34` HP and `300` currency on collision (money clamped at `0`).
- [x] Overhead billboards spawn at `BILLBOARD_Y = 225.0f` (`35%` weight) and deduct exactly `49` HP on collision with no money penalty.
- [x] Billboards display cycling 2060 labels (`NYC -> LDN`, `AEROHOP`, `2060`, `SAVE MONEY`) mounted on slim pylons.
- [x] Spawning enforces a minimum horizontal gap scaled with current speed (`max(320.0f, speed * 0.85f)`) so patterns remain fair.
- [x] Colliding sets `invuln_timer = 0.75f` and flags the hazard as hit to prevent repeated damage from a single overlap.

## Technical Notes

- Types: `HazardType`, `Hazard`, `Rect`, `rects_overlap` in `src/game.hpp`.
- Player hitbox is inset by `6 px` for fair arcade collision feel.
- Hazards scroll left at `speed * dt` and are removed once `x + w < -60.0f`.

## Definition of Done

- [x] Random car damage, money penalty, clamping, and invulnerability verified in `tests/test_game.cpp`.
- [x] Billboard `49` HP damage verified in `tests/test_game.cpp`.
- [x] Verified no impossible back-to-back spawns occur during runs.
