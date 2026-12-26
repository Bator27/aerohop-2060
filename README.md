# AeroHop 2060

## Elevator Pitch
AeroHop 2060 is a 2D side-view, one-button endless car jumper set in 2060 with a retro neon synthwave visual style. Players drive along an endless overpass from New York to London, holding a single button (or tapping the screen on mobile) to jump over traffic while avoiding overhead billboards. Built as a lightweight, free, fully offline C++20 game with no ads or in-app purchases, version 1.0 delivers the complete City loop: a red sporty car rolling out of the `2060 AUTO SALOON`, two-way traffic and combo hazards, the **Pit & Service Shop** (6 upgrades), independent **Auto Revive** / **Auto Nitro** toggles, audio **Settings**, an end-of-run prize **wheelspin** with rare drops, a first-launch local age prompt, and 17 procedurally synthesised sounds plus background music.

## Documents

| Document | ID | Scope | Reference |
| --- | --- | --- | --- |
| [Design Summary](aerohop-2060-design-summary.md) | AH2060-DESIGN-01 | Full vision & post-v1.0 roadmap | Design baseline |
| [Issues](issues/) | AH2060-V1-ISSUES | v1.0 task breakdown (`#1`–`#14`) | Individual issue files |
| [MIT Licence](LICENSE) | LICENSE | Project licence & warranty disclaimer | MIT |
| [Privacy Policy](PRIVACY.md) | PRIVACY | Offline-only privacy & local storage policy | Offline / no data sent |
| [Third-Party Licences](THIRD_PARTY_LICENSES.md) | THIRD-PARTY | `raylib` and bundled dependency notices | zlib/libpng |

## Goals (v1.0)
**One-button variable jump with smooth speed easing:** Press to hop and hold longer to glide higher up to a capped ceiling (`MAX_AIR_Y = 164`), with a timer-based jump bar and smoothly eased jump/Nitro speed transitions (no abrupt `km/h` jumps or multiplier stacking).
**Neon City overpass and two-way traffic:** Scroll through a twilight City skyline with 4 randomised NPC silhouettes (**Cyber Sedan**, **Delivery Van**, **Wedge Sportster**, **Cyber Pickup**) in oncoming and slower overtaking lanes, plus converging car+billboard combos and two-car convoys.
**Score, multiplier, and economy:** Start with `100 HP` and `1000` currency; grow score and income (`10/s` base) with a linear `+0.015x/s` multiplier and `K` currency formatting.
**Pit & Service Shop (6 upgrades):**
- **Double Jump Kit (`50K`):** 4-nozzle mid-air thruster burst.
- **Jump Suspension (5 levels: `20K` / `40K` / `80K` / `160K` / `200K`):** Controlled jump distance and hang-time gains.
- **Chassis Armor (3 levels: `40K` / `80K` / `120K`):** Raises max health `100 -> 133 -> 166 -> 200 HP`.
- **Engine Tuning (5 levels: `60K` / `110K` / `180K` / `270K` / `400K`):** Higher top speed traded for up to `2.25x` score and `1.50x` income.
- **Revive Token (`50K`, `+10K` per purchase, capped at `200K`, max 1 held):** Saves the car from one fatal crash with full HP and brief invulnerability.
- **Nitro Boost x5 (`100K`, 1 pack / 5 charges per run):** `2.6s` invulnerable speed surge with `2x` score and income.
**Auto-buy toggles:** Independent **AUTO REVIVE** and **AUTO NITRO** switches in both the menu and Shop automatically restock missing consumables before each run starts when funds allow.
**Chest wheelspin and audio settings:** Animated prize reel at breakdown (`Bronze` → `Neon 2060` tiers) with rare **Revive Token** (`1%`) and **1-run Double Jump** (`8%`) drops, plus independent **MUSIC** and **SOUND EFFECTS** mute toggles.
**Procedural copyright-free audio:** 17 original C++20 DSP sound effects and a seamless 120 BPM City synthwave soundtrack synthesised at startup (zero external audio files; future Desert track kept lazy-loaded).
**Mobile-ready C++20 architecture:** Separate pure C++20 game logic and DSP synthesis from the `raylib` rendering and input layer so the codebase targets Windows, Linux, Android (NDK / raymob), and mobile web browsers (Emscripten WebAssembly).

## Non-Goals (v1.0)
**No extra biomes or weather:** Desert, forest, and winter biomes, mud/sand roads, rain, and tip boards are deferred to post-v1.0.
**No extra cars or avatars:** The secret 100k scanner supercar and selectable avatars/outfits are outside v1.0.
**No road garages, gas stations, or checkpoints:** Runs always restart from the saloon.
**No tyres or hard mode:** Rain/winter tyres, spare tyre management, fuel drain, and the 1.5x hard-mode switch are deferred.
**No localisation yet:** v1.0 ships in English; German and Hungarian translations are planned later.
**No ads, networking, real-money purchases, or online saves:** The game stays 100% offline with local storage only.

## Developer

| Name | Role Summary | Scope |
| --- | --- | --- |
| Zádori-Fekete Dávid | **Solo Developer:** Game design, C++20 architecture, gameplay physics, hazards, shop economy, procedural DSP audio, testing, and documentation | Issues [#1](issues/01-project-setup-and-mobile-ready-architecture.md)–[#14](issues/14-nitro-boost-engine-tuning-and-jump-balance.md) |

*Transparency note:* As planned in the [Design Summary](aerohop-2060-design-summary.md), AI assistance was used during v1.0 implementation and documentation.

## Completed Features (v1.0)

| Feature Name | Issue | Priority | Status |
| --- | --- | --- | --- |
| **Project Setup and Mobile-Ready Architecture** | [#1](issues/01-project-setup-and-mobile-ready-architecture.md) | High | Done |
| **Saloon Start Screen and Single Start Button** | [#2](issues/02-saloon-start-screen-and-single-start-button.md) | High | Done |
| **City Scrolling Road and Player Car** | [#3](issues/03-city-scrolling-road-and-player-car.md) | High | Done |
| **One-Button Variable Jump and Timer Bar** | [#4](issues/04-one-button-variable-jump-and-timer-bar.md) | High | Done |
| **City Hazards: Random Cars and Billboards** | [#5](issues/05-city-hazards-random-cars-and-billboards.md) | High | Done |
| **HUD, Score, Multiplier, and Economy** | [#6](issues/06-hud-score-multiplier-and-economy.md) | High | Done |
| **Car Breakdown, End-of-Run Chest, and Saloon Restart** | [#7](issues/07-car-breakdown-end-of-run-chest-and-saloon-restart.md) | High | Done |
| **v1.0 Testing and Balance Verification** | [#8](issues/08-v1-testing-and-balance-verification.md) | Medium | Done |
| **Combo Hazards, Red Player Car, and Pit & Service Shop** | [#9](issues/09-combo-hazards-red-car-and-service-shop.md) | High | Done |
| **Five-Stage Jump Suspension Upgrade** | [#10](issues/10-five-stage-jump-upgrade.md) | High | Done |
| **Procedural Sound Effects** | [#11](issues/11-procedural-ai-sound-effects.md) | High | Done |
| **Chest Wheelspin, Background Music, and Age Prompt** | [#12](issues/12-wheelspin-music-and-age-prompt.md) | High | Done |
| **Chassis Armor Upgrade and Revive Token** | [#13](issues/13-armor-upgrade-and-revive-token.md) | High | Done |
| **Nitro Boost, Engine Tuning, and Base Jump Balance** | [#14](issues/14-nitro-boost-engine-tuning-and-jump-balance.md) | High | Done |

## Technical Setup

- **Language:** C++20 (portable core with zero external dependencies in `src/game.hpp`, `src/game.cpp`, `src/audio_synth.hpp`, and `src/audio_synth.cpp`).
- **Graphics & Input:** `raylib` (supports Windows, Linux, Android via NDK/raymob, and mobile web browsers via Emscripten WebAssembly).
- **Virtual Resolution:** `960 x 540` landscape canvas scaled cleanly via `Camera2D` and `BeginScissorMode` letterboxing with unified touch, mouse, and keyboard input.
- **Audio:** 17 procedural 44.1 kHz 16-bit mono buffers synthesised in pure C++20 at startup (the reserved Desert soundtrack is lazy-loaded only when requested).
- **Build System:** `Makefile` supporting Windows (MSYS2 UCRT64 + `mingw32-make`), Linux (`make`), and Emscripten web builds (`emmake make web`).
- **Testing:** Standalone `<cassert>` unit test suite in `tests/test_game.cpp` (17 tests covering physics, hazards, shop economy, auto-buy, wheelspin odds, persistence, and procedural audio quality).
- **Save File:** Local plain-text key-value file (`save.dat`, ignored by `.gitignore`) written atomically via `.tmp` + rename.

## Getting Started

### Windows (MSYS2 UCRT64)

Make sure `g++`, `mingw32-make`, and `raylib` are installed (`pacman -S --needed mingw-w64-ucrt-x86_64-raylib`). From the project directory:

```powershell
mingw32-make test     # Compile and run unit tests (17/17)
mingw32-make          # Build aerohop2060.exe
.\aerohop2060.exe    # Launch the game
```

### Linux

Install `g++`, `make`, and `raylib` development headers via your package manager, then run:

```bash
make test
make
./aerohop2060
```

### Mobile (Web Browser / Android)

- **Mobile Web (iOS & Android browsers via WebAssembly):** Install the Emscripten SDK (`emsdk`) and raylib built for `PLATFORM_WEB`, then run `emmake make web`. Serve `web/index.html` over HTTP(S) on your phone and tap the screen to play.
- **Native Android:** Compile `src/main.cpp`, `src/game.cpp`, `src/audio.cpp`, and `src/audio_synth.cpp` using the Android NDK with a raylib Android template (such as `raymob`), as `src/main.cpp` already uses a letterboxed virtual canvas and unified touch input.

## Project Structure

```
aerohop-2060/
├── README.md
├── LICENSE                           # MIT Licence
├── PRIVACY.md                        # Offline privacy & local storage policy
├── THIRD_PARTY_LICENSES.md           # raylib & bundled dependency notices
├── aerohop-2060-design-summary.md   # Full game design document
├── Makefile                          # Windows, Linux, Web build & test targets
├── .gitignore
├── src/
│   ├── game.hpp                      # Constants, data types, core API (no raylib)
│   ├── game.cpp                      # Physics, spawning, collisions, economy, save/load
│   ├── audio_synth.hpp               # Procedural DSP SFX API (no raylib)
│   ├── audio_synth.cpp               # 17 copyright-free C++20 synthesised sounds & music
│   ├── audio.hpp                     # raylib audio playback wrapper & loop controller
│   ├── audio.cpp                     # Wave loading, lazy music loading, polyphonic aliases
│   └── main.cpp                      # raylib window, Camera2D scaling, input, City rendering
├── tests/
│   └── test_game.cpp                 # 17 assert-based unit tests for core logic & DSP audio
└── issues/
    ├── 01-project-setup-and-mobile-ready-architecture.md
    └── ... (#02–#14)
```

**Why this structure:** Keeping `src/game.*` and `src/audio_synth.*` free of `raylib` keeps all physics, economy, persistence, and audio synthesis completely portable and testable in milliseconds without opening a window. `src/main.cpp` stays a thin rendering and input layer reusable across desktop, mobile web, and Android builds.

**How it may evolve:** For post-v1.0 milestones (Desert/Forest/Winter biomes, road garages, gas stations, tyres, hard mode, secret scanner supercar, and localisation into German and Hungarian), rendering can split into `src/render_*.cpp`, biomes into data-driven configs, and user-facing strings into a localisation table.

## Controls

| Action | Desktop | Mobile / Touch |
| --- | --- | --- |
| Menu / Shop / Settings Navigation | `TAB` / `SHIFT+TAB` or Arrow keys to move focus; `ENTER` / `SPACE` to activate; `ESC` / `BACKSPACE` to go back | Tap buttons directly |
| Start / Restart | Click **START**, `SPACE`, or `ENTER` | Tap **START** |
| Open / Close Shop | Focus **SHOP** + `ENTER`/`SPACE` (or click); `BACK TO ROAD`, `ESC`, or `BACKSPACE` to close | Tap **SHOP** / **BACK TO ROAD** |
| Jump / Double Jump | Hold `SPACE`, `UP`, or Left Mouse (tap again in mid-air once unlocked) | Hold / tap again in mid-air |
| Nitro Boost (when charged) | Press `SHIFT`, `N`, Right Mouse, or click HUD **NITRO** button | Tap HUD **NITRO** button |
| Auto Revive / Auto Nitro | Focus + `ENTER`/`SPACE` (or click) in Menu, Breakdown, or Shop | Tap either toggle button |
| Settings (Audio & Data) | Focus **SETTINGS** + `ENTER`/`SPACE` (or click); toggle Music / Sound Effects or use **DELETE LOCAL SAVE** (2-step reset; `ESC` / `BACKSPACE` to close) | Tap **SETTINGS** / **BACK** |
| First-Launch Age Prompt | Type digits, `BACKSPACE`, arrow keys, `ENTER` | Tap `-5`/`-1`/`+1`/`+5`, **CONTINUE** |
| Skip Chest Wheelspin | `SPACE` or `ENTER` while spinning | Tap the prize reel |

## Privacy & Offline Design

AeroHop 2060 runs **100% offline** (see [PRIVACY.md](PRIVACY.md) for the full policy):
- Zero network requests, accounts, analytics, telemetry, ads, or real-money purchases.
- All progress—including the first-launch age prompt—is stored exclusively on your own device in local `save.dat`.
- You can erase all local data at any time via **SETTINGS -> DELETE LOCAL SAVE** (two-step confirmation) or by deleting `save.dat`.
- The end-of-run chest wheelspin uses in-game earned currency only and involves no real money.

## Licences

- **AeroHop 2060:** Released under the [MIT Licence](LICENSE).
- **raylib & bundled libraries:** See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
- **Non-profit & non-affiliation:** AeroHop 2060 is an independent, free, non-profit open-source practice project and is not affiliated with or endorsed by any third-party game, company, or brand.

## Known Limitations (v1.0)

- Actual mobile binary packaging (`.apk` / `.wasm`) is not pre-built in this repository; it requires the Android NDK or Emscripten SDK.
- Visuals are procedural `raylib` 2D geometry (no external sprite sheets yet).
- Currency uses the `K` suffix and a placeholder coin-`W` icon.
