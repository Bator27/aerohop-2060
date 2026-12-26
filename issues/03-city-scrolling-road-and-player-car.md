# Issue #3: City Scrolling Road and Player Car

| Field | Value |
| --- | --- |
| ID | OP2060-03 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `visuals`, `city`, `v1.0` |
| Status | Done |

## Summary

Render the basic **City** biome in a retro neon synthwave 2060 sunset palette with scrolling parallax silhouettes, overpass arches, moving asphalt road markings, and the single sporty unbranded player car.

## Acceptance Criteria

- [x] Sunset violet-to-coral gradient sky with a stylised retro sun disc.
- [x] Parallax scrolling skyline silhouettes and overpass pillars behind the road.
- [x] Road markings scroll proportionally to `GameState::speed` (`START_SPEED = 320.0f` accelerating to `MAX_SPEED = 920.0f`).
- [x] Sporty unbranded 2060 car sits cleanly on `ROAD_Y` with rotating wheels and neon underglow.
- [x] Invulnerability blink and brief hit-flash feedback trigger after collisions.

## Technical Notes

- Constants: `VIRTUAL_W = 960.0f`, `VIRTUAL_H = 540.0f`, `ROAD_Y = 430.0f`, `CAR_X = 150.0f`, `CAR_W = 84.0f`, `CAR_H = 38.0f`.
- Progression: `speed = min(MAX_SPEED, START_SPEED + elapsed_sec * SPEED_ACCEL)`.
- All graphics are procedural `raylib` 2D shapes in `src/main.cpp` (zero external asset dependencies for v1.0).

## Definition of Done

- [x] City scene stays readable at both starting speed and high speed.
- [x] Car visual hitbox matches gameplay collision bounds.
- [x] Compiles cleanly with no warnings.
