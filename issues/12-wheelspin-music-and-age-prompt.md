# Issue #12: Chest Wheelspin, Background Music, and First-Launch Age Prompt

| Field | Value |
| --- | --- |
| ID | OP2060-12 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `audio`, `ui`, `onboarding` |
| Status | Done |

## Summary

Complete the final three pre-v1.0 polish items: an animated neon chest **wheelspin** reel on breakdown, a warm copyright-free procedural **synthwave background music** loop, and a one-time **age prompt** on first launch stored locally in `save.dat`.

## Acceptance Criteria

- [x] First launch (`profile.age == 0`) shows `GamePhase::AgePrompt` with keyboard digit entry, `-5` / `-1` / `+1` / `+5` touch/mouse buttons, validation (`1..120`), and persistence in `save.dat`.
- [x] Returning players with a valid saved age skip straight to `GamePhase::SaloonStart`.
- [x] `finish_run()` builds a 44-slot `ChestWheel` matching the earned chest tier (`Bronze` / `Silver` / `Gold` / `Neon 2060`) with the exact reward placed at `WHEEL_WINNER_INDEX = 38`.
- [x] Breakdown screen plays a smooth `4.85s` ease-out (`pow 4.6`) horizontal wheelspin with clipped reel rendering, `WheelTick` detent SFX, skip support (`SPACE`/`ENTER` or tap reel), `ChestReward` reveal chime, and celebratory sparks.
- [x] Pure C++20 `synth_city_music_loop()` generates a seamless 8-bar, 120 BPM Neon Miami / Outrun loop for the City biome (`Fmaj7 -> G6 -> Em7 -> Am7 | Fmaj7 -> G6 -> Am7 -> G6`, 16th bass, detuned analog poly-pads, 4-on-the-floor drums, lead hook with echo), while preserving the original 112 BPM track as `SfxId::DesertMusicLoop` for the future Desert biome.
- [x] Floating mute button removed; a dedicated **SETTINGS** menu button lets players independently toggle **Music** (`music_muted`) and **Sound Effects** (`sfx_muted`), persisted in `save.dat` with legacy `muted=1` migration.

## Technical Notes

- Files: `src/game.hpp`, `src/game.cpp`, `src/audio_synth.hpp`, `src/audio_synth.cpp`, `src/audio.cpp`, `src/main.cpp`, `tests/test_game.cpp`.
- New audio IDs: `SfxId::WheelTick`, `SfxId::MusicLoop` (City Miami), and `SfxId::DesertMusicLoop` (saved Desert track) — 16 total procedural sounds.
- New core helpers: `needs_age_prompt`, `set_player_age`, `build_chest_wheel`.

## Definition of Done

- [x] Unit tests verify age validation/persistence, chest wheelspin generation across all four tiers, and all 15 procedural audio buffers including seamless music loop continuity.
- [x] `mingw32-make test` and `mingw32-make` build cleanly with zero warnings or errors.
