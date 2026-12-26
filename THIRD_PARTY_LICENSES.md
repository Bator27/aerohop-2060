# Third-Party Licences

All AeroHop 2060 gameplay code, procedural 2D graphics, sound effects, and background music (`src/audio_synth.cpp`) are original and generated in-repo with zero third-party media assets (no external sprites, textures, fonts, or audio files).

## raylib

AeroHop 2060 links against **raylib** for windowing, 2D rendering, input handling, and audio playback.

- **Licence:** zlib/libpng License
- **Copyright:** Copyright (c) 2013-2026 Ramon Santamaria (@raysan5)
- **Website:** https://www.raylib.com/

```text
This software is provided "as-is", without any express or implied warranty. In no event
will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial
applications, and to alter it and redistribute it freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not claim that you
     wrote the original software. If you use this software in a product, an acknowledgment
     in the product documentation would be appreciated but is not required.

  2. Altered source versions must be plainly marked as such, and must not be misrepresented
     as being the original software.

  3. This notice may not be removed or altered from any source distribution.
```

## Bundled Dependencies in raylib (Compiled Binaries)

When distributing pre-built binaries linked statically against raylib, note that raylib internally bundles:

- **GLFW** — zlib/libpng License (https://www.glfw.org/)
- **miniaudio** — Public Domain / MIT No Attribution (https://miniaud.io/)
