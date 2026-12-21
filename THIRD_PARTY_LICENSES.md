# Third-Party Licenses

Project VITAnum is licensed under the **GNU General Public License v3.0 (GPL-3.0)** (see [LICENSE](LICENSE)) to ensure full license compatibility with its statically linked PlayStation Vita graphics libraries (`SceShaccCgExt` under GPL-3.0, `vitaGL` and `vitaShaRK` under LGPL-3.0) and `metang` (Apache-2.0).

Below is the complete inventory of third-party components, submodules, vendored code, and host tools used by this repository.

---

## Summary Table

| Component | Author / Maintainer | Path / Source | License |
| --- | --- | --- | --- |
| `platinum` (upstream C port) | xgcModding (+ `pret/pokeplatinum` community) | `engine/` (`xgcModding/platinum`) | No top-level license in upstream repo; clean-room/decompilation code with no ROM assets |
| `libntr` | cybervisi0n | `engine/subprojects/libntr` (`6bee6224`) | MIT |
| `libntrsystem`, `libntrwifi`, `libntrdwc`, `libvct` | cybervisi0n | `engine/subprojects/*` | Upstream companion libraries (no separate LICENSE file in upstream checkouts) |
| `metang` | lhearachel | `engine/subprojects/metang` (`d616519c`) | Apache-2.0 |
| `SceShaccCgExt` | bythos14 | `toolchain/SceShaccCgExt` (`10219236`) | **GPL-3.0** |
| `vitaGL` | Rinnegatamante | `toolchain/vitaGL` (`a226645a`) | **LGPL-3.0** |
| `vitaShaRK` | Rinnegatamante | `toolchain/vitaShaRK` (`df24065e`) | **LGPL-3.0** |
| `math-neon` | Lachlan Tychsen-Smith (Vita port: Rinnegatamante) | `toolchain/math-neon` (`0faab814`) | MIT (Expat) |
| `SDL2` | Sam Lantinga / libsdl-org | `toolchain/SDL2` | zlib License |
| `ENet` | Lee Salzman | `toolchain/ENet` (`2662c0de`) | MIT |
| `PicoSHA2` | okdshin | `toolchain/PicoSHA2` (`161cb3fc`) | MIT |
| `nds-interp` | Ivan Roberto de Oliveira (`StrikerX3`) | `runtime/platform/third_party/nds_interp/` | MIT |
| `stb_vorbis.c` | Sean Barrett (`nothings`) | `runtime/third_party/stb_vorbis.c` | Public Domain / MIT |
| `nitrogfx` | YamaArashi, red031000 | `engine/tools/nitrogfx` | MIT |
| `nitrobtx` | nitrobtx authors | `engine/tools/nitrobtx` | **GPL-3.0** |
| `nitrosfx` | h2o-DS | `engine/tools/nitrosfx` | **LGPL-2.1** |
| `pugixml` | Arseny Kapoulkine | `engine/tools/*` | MIT |
| `optparse` | Christopher Wellons | `engine/tools/nitrobtx/include/external/optparse` | Unlicense (Public Domain) |

---

## License Notices for Vendored & Linked Libraries

### `nds-interp` — MIT License
```text
Copyright (c) 2021 Ivan Roberto de Oliveira

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

### `stb_vorbis.c` — Public Domain / MIT Dual License
```text
stb_vorbis - Ogg Vorbis audio decoder - v1.25
Original version written by Sean Barrett in 2007.
http://nothings.org/stb_vorbis/

Dual-licensed under the MIT License or the Unlicense (Public Domain).
Full license text is preserved at the end of runtime/third_party/stb_vorbis.c.
```

### `SceShaccCgExt` — GNU General Public License v3.0
- Source: <https://github.com/bythos14/SceShaccCgExt>
- License: GPL-3.0 (see root [LICENSE](LICENSE)).

### `vitaGL` & `vitaShaRK` — GNU Lesser General Public License v3.0
- Sources:
  - <https://github.com/Rinnegatamante/vitaGL>
  - <https://github.com/Rinnegatamante/vitaShaRK>
- License: LGPL-3.0 (incorporating GPL-3.0 with additional permissions; full texts in `toolchain/vitaGL/COPYING.LESSER` and `toolchain/vitaShaRK/LICENSE`).

### `math-neon` — MIT (Expat) License
- Original author: Lachlan Tychsen-Smith; Vita port: <https://github.com/Rinnegatamante/math-neon>
- License: MIT (Expat).

### `SDL2` — zlib License
```text
Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

### `ENet` — MIT License
```text
Copyright (c) 2002-2024 Lee Salzman
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), under
the terms of the MIT License (see toolchain/ENet/LICENSE).
```

### `PicoSHA2` — MIT License
```text
Copyright (c) 2017 okdshin
Licensed under the MIT License (see toolchain/PicoSHA2/LICENSE).
```

### `libntr` — MIT License
```text
Copyright (c) 2026 cybervisi0n
Licensed under the MIT License (see engine/subprojects/libntr/LICENSE).
```

### `metang` — Apache License 2.0
```text
Licensed under the Apache License, Version 2.0 (see engine/subprojects/metang/LICENSE).
Compatible with GPL-3.0.
```

### `nitrogfx` — MIT License
```text
Copyright (c) 2015 YamaArashi, 2021-2026 red031000
Licensed under the MIT License (see engine/tools/nitrogfx/LICENSE).
```
