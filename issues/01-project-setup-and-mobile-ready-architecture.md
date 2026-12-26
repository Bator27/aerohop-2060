# Issue #1: Project Setup and Mobile-Ready Architecture

| Field | Value |
| --- | --- |
| ID | OP2060-01 |
| Type | Architecture / Setup |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `setup`, `architecture`, `mobile`, `v1.0` |
| Status | Done |

## Summary

Establish the C++20 project layout, cross-platform `Makefile`, and strict separation between portable game logic and the `raylib` presentation layer so **AeroHop 2060** runs cleanly on desktop (Windows/Linux) and stays ready for mobile deployment (Android NDK and Emscripten WebAssembly).

## Acceptance Criteria

- [x] `src/game.hpp` and `src/game.cpp` contain zero `raylib` or OS-specific includes.
- [x] `src/main.cpp` renders to a fixed `960 x 540` virtual canvas (`RenderTexture2D`) scaled with letterboxing for any screen aspect ratio.
- [x] `src/main.cpp` supports `#if defined(PLATFORM_WEB)` via `emscripten_set_main_loop`.
- [x] `Makefile` provides `all`, `test`, `web`, and `clean` targets, auto-detecting Windows vs Linux link flags.
- [x] `.gitignore` excludes compiled binaries, object files, web outputs, IDE folders, and local save files (`save.dat`).

## Technical Notes

- Files: `Makefile`, `.gitignore`, `src/game.hpp`, `src/game.cpp`, `src/main.cpp`.
- Toolchain verified on Windows with MSYS2 UCRT64 (`g++` GCC 16.2, `mingw32-make`, `raylib`).
- Touch input and mouse/keyboard inputs are unified in `src/main.cpp` so the same gameplay loop works seamlessly on phones and PCs.

## Definition of Done

- [x] Project builds cleanly with `-std=c++20 -Wall -Wextra`.
- [x] Core logic compiles and passes tests without linking `raylib`.
- [x] Documentation (`README.md`) explains Windows, Linux, and mobile build steps.
