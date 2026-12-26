# Issue #11: Procedural AI-Generated Sound Effects

| Field | Value |
| --- | --- |
| ID | OP2060-11 |
| Type | Feature |
| Priority | High |
| Milestone | v1.2 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `audio`, `dsp`, `accessibility` |
| Status | Done |

## Summary

Add a 100% copyright-free, AI-authored procedural DSP sound effects system written in pure C++20 with zero external audio files. Every sound is synthesised offline at startup and played through `raylib`, preserving full offline support and single-binary portability across desktop, Android, and Emscripten web builds.

## Acceptance Criteria

- [x] Pure C++20 synthesiser (`src/audio_synth.hpp`, `src/audio_synth.cpp`) generates 13 distinct 44.1 kHz 16-bit mono PCM sound effects with zero `raylib` dependency.
- [x] Gameplay events (`RunEvents`) fire cleanly on single ticks for ground jump, double jump, landing (with impact velocity), car collision, billboard collision, and car breakdown.
- [x] `raylib` playback wrapper (`src/audio.hpp`, `src/audio.cpp`) loads PCM buffers safely without calling `UnloadWave`, provides 2 aliases per one-shot for polyphony, unloads aliases before base sounds, and handles missing audio devices gracefully.
- [x] Continuous seamless loops for `EngineLoop` (pitch and volume linked to speed) and `ThrusterHoldLoop` (pitch linked to jump bar charge).
- [x] Persistent `muted` flag in `Profile` / `save.dat` with backward compatibility and corruption fallback.
- [x] Accessible mute toggle button across all screens and `M` keyboard shortcut; clicking mute during gameplay never triggers a jump or menu action.
- [x] Delayed `ChestReward` arpeggio (`0.55s` after breakdown) scaled in pitch by chest tier so it never clashes with the crash sound.

## Technical Notes

- Files: `src/game.hpp`, `src/game.cpp`, `src/audio_synth.hpp`, `src/audio_synth.cpp`, `src/audio.hpp`, `src/audio.cpp`, `src/main.cpp`, `Makefile`, `tests/test_game.cpp`.
- Synthesised SFX (`SfxId`): `Jump`, `DoubleJump`, `Land`, `HitCar`, `HitBillboard`, `CarBroken`, `ChestReward`, `StartRun`, `UiClick`, `ShopInstall`, `ShopDenied`, `EngineLoop`, `ThrusterHoldLoop`.
- DSP building blocks: deterministic `xorshift32` noise, sine/triangle/saw/pulse oscillators, time-varying one-pole low-pass and high-pass filters, slapback feedback delay, soft `tanh` saturation, anti-click fades, and equal-power tail-to-head crossfading for seamless loops.
- All audio waveforms are generated directly by original C++20 DSP code with no third-party samples or recordings.

## Definition of Done

- [x] Unit tests verify `muted` persistence, `RunEvents` tick lifecycle, and signal quality (length, RMS energy, non-clipping peak, DC offset, and loop seam continuity) for all 13 sounds.
- [x] `mingw32-make test` and `mingw32-make` build cleanly with zero warnings or errors.
