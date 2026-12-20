# Build WASM — Pool 'm Up

This guide builds the browser prototype with Emscripten. The browser port must reproduce the supported original using the same recovered C++ as Windows. Its parity checks include logical frames, pointer events at different canvas scales, timing, audio and complete matches. See the [classic recompilation requirements](../specs/001-cross-platform-port/spec.md#classic-recompilation-requirements).

## Prerequisites (already installed on this machine)

Emscripten SDK installed in `C:\Users\Public\poolup-toolchain\emsdk`
(no git, no administrator):

- Emscripten 7.0.3
- Node 24.19.0
- Python 3.13.3 (emsdk built-in)

## Build

```powershell
# Emscripten SDK environment
$env:EMSDK = "C:/Users/Public/poolup-toolchain/emsdk"
$env:PATH  = "C:\Users\Public\poolup-toolchain\emsdk;C:\Users\Public\poolup-toolchain\emsdk\upstream\emscripten;$env:PATH"

cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="C:\Users\Public\poolup-toolchain\emsdk\upstream\emscripten\cmake\Modules\Platform\Emscripten.cmake" `
  -DCMAKE_MAKE_PROGRAM="C:\Users\Public\poolup-toolchain\ninja\ninja.exe"

ninja -C build-wasm
```

Or use the `web\build_wasm.bat` script, which does all this.

Output (in `web/`):

- `poolup.js` — glue JavaScript
- `poolup.wasm` — WebAssembly module

CMake automatically generates both in the `web/` directory, along with
`index.html`.

## Implementation

Serve the repository with a local HTTP server (WASM cannot be opened
direto via `file://`):

```powershell
python -m http.server 8765 --bind 127.0.0.1
```

Open `http://127.0.0.1:8765/web/index.html`, choose the file and click
**Start Game**.

## What the module accepts

- `PoolEmUp.MSF` directly, or
- Pre-installed ZIP containing `.../PoolEmUp.MSF` (the path is searched without
  the difference between capitals), or
- ZIP with stored inputs (method 0) or deflate (method 8) — the reader
  He's already got both of them.

Everything is processed locally in the browser; nothing is sent to servers.

## Controls

| Input | Action |
| --- | --- |
| `N` | New Game |
| `Enter` / `C` | Continue |
| Pointer and primary mouse button | Aim at the table, hold to charge, and release to shoot |
| `1` / `2` | One or two players |
| `S` | Toggle sound effects |
| `M` | Music on/off |
| `P` | Pause |
| `Esc` | Back or exit |
| `Q` | Exit |

## Headless test (Node)

The module works without a browser, which lets you automate checks:

```js
const m = require("./web/poolup.js");
m.onRuntimeInitialized = () => {
  const fs = require("fs");
  const msf = fs.readFileSync("Pool 'm Up/Media/PoolEmUp.MSF");
  const ptr = m._malloc(msf.length);
  m.HEAPU8.set(msf, ptr);
  console.log(m._poolup_load_package(ptr, msf.length)); // 0 = ok
  m._free(ptr);
  for (let i = 0; i < 60; i++) m._poolup_run_frame();
  console.log(m._poolup_has_game()); // 1
};
```

## Output structure

```
web/
├── index.html      (player page)
├── poolup.js       (glue)
├── poolup.wasm     (module)
└── poolup_bindings.cpp (entry point source)
```
