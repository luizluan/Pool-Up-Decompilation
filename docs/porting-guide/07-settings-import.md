# Phase 7: settings keys and installer import

## 7.1 Settings (checklist item 20)

Already ported: `poolemup.ini [Settings] SoundTrack`, `SoundEffects` (`0x409e80`), the `[HighScores]` section. Missing:

- `Lost` (`app+0xf4`, bool, default 0). Nothing found that reads `app+0xf4`. Search the whole dump for `+0xf4\]` in app-class methods (the app object is the one that owns `0x40a4a0`; do not confuse with the game screen's own `+0xf4` music index). If no reader exists, store and write it back unchanged (the original does) and note that no behaviour depends on it.
- `[Paths] UploadPath` (`app+0x2ac`, default `"Upload\"`): model it as a string setting. It is only used by the Hall of Fame HTML export (phase 3 item 7).
- `0x40a2a0` writes `[Settings]` back; mirror the key set and order exactly.
- `0x40c3d0` fallback: when `Media\PoolEmUp.MSF` cannot be opened relative to the working directory, the original reads `[Paths] MediaPath` from `<exe-basename>.ini` (built by `0x42dc10`). Port as a platform storage lookup on the native host; the browser has no such path and keeps its package loader.

Tests: `ini_tests` style round trip; a default-values test (`SoundTrack`/`SoundEffects` default 1, `Lost` 0, `UploadPath` `Upload\`).

## 7.2 Installer import (T005, T006, T008, T009)

Blocked today: `input/` is empty and the setup format is unknown. Do not fabricate a format.

1. Ask the user for the setup file once, placing it in `input/` (it stays out of git). That is the only legitimate request for user-provided material, and it is a file, not a screenshot.
2. Identify the format statically: read the first bytes (magic), then compare with known installer families. Never execute it (constitution V, `AGENTS.md`).
3. Write the extractor in C++ in `src/import/setup/` with the same safety rules as the ZIP reader: reject traversal, links, duplicates, excessive counts, truncation and unknown versions; tests for each malformed case.
4. Produce the FR-005 pair (`Pool 'm Up.exe`, `PoolEmUp.MSF`) and check the SHA-256 values listed in `HANDOFF.md` ("Reference data").
5. Wire the importer to both hosts (native file picker, browser file input).

## 7.3 Enhancement package (only after parity)

AI upscaling and other improvements start only after phases 1–8 are done and verified. Per the constitution the package stays local and ignored by git, and only its inclusion and activation may be configurable.
