# Decompilation — Overview of the original architecture

**Source**: `Pool 'm Up.exe` (SHA-256 `efc7b17f…`, PE32, 442.368 bytes)
**Pseudocode**: 2,261 functions in `_analysis/decompiled/functions/`
(`0x401000–0x450fff`, ~78 thousand lines, Ghidra 12.2)
**Machinic Catalogue**: `docs/decompilation/catalog/functions.csv`,
`callgraph.json`, `clusters.json` (gerados por
`scripts/analysis/scan_functions.py` — reproduceable from
local decompilation, not versioned)

Every statement below is accompanied by the address of the evidence.
Divination: if you don't have an address, it's marked as a hypothesis.

---

## 1. Technical overview

| Layer | Observed technology |  Evidence |
|---|---|---|
| Janela/framework | MFC (CWinApp/CWnd), ANSI | imports USER32 `GetMessageA`, `DefDlgProcA`, `WinHelpA` |
| Rendering |  Pure GDI on DIB 8 bpp with palette | imports `CreateDIBSection`, `SetDIBColorTable`, `BitBlt`, `CreatePalette` |
| Audio | WINMM `waveOut` + RIFF via `mmio` | imports `waveOutOpen/Write/GetPosition`, `mmioOpenA/Descend/Ascend/Read` |
| Config | INI (`GetPrivateProfileStringA`) + registro | KERNEL32/ADVAPI32 |
| Distribution | `ShellExecuteA` (abre links), WINSPOOL (imprimir) | SHELL32/WINSPOOL |
| Time | `GetTickCount` / `timeGetTime` |  several, e.g. `0x434970` |
| Entry | `GetKeyState`, `MapVirtualKeyA`, mouse messages | `0x44a…` |

**There is no DirectX/OpenGL** — all drawing is GDI. The target game is 640×480,
8 bpp, bottom-up, with RCX `poolemup` palette (id 100).

## 2. Organization by clusters (heuristic scan)

```
logic (no API)          1870   <- game engine
runtime/crt              129   <- statically linked VC6 CRT
ui/render                128
uses MSF resources        59   <- screens and content (linked by ID)
render (GDI)              48
blit/palette                5   <- 0x41e5f0 0x41e960 0x41edb0 0x41f100 0x4447e0
config (INI/registry)      5
message loop          4   <- 0x434970 0x449518 0x44a430 0x44a91c
audio (waveOut/mmio)       6
printing                  4
input (keyboard)          2
```

## 3. Program lifecycle loop

- `0x42bbc0` — **WinMain/loop principal** (MFC `CWinApp::Run`-like):
  `GetTickCount` + `PeekMessageA` + timer at `this+0x88/0x9c/0xa0`
  (no flamers = CRT entry point).
- `0x434970` — `PeekMessageA` message pump (54 bytes).
- `0x449518`, `0x44a430`, `0x44a91c` — auxiliary message loops (modal/looping).
- The game is directed by **timer** (`this+0x9c` period) and not by
   fixed clock; see §6.

## 4. Resource system (MSF)

- Loader by id: `FUN_0041d190(obj, id, 0, 0)` (e.g. `0x413460`
  carrega ids `0x1389–0x138c` = 5001–5004).
- MSF ids appear **literally in code**, which allows
  nominate entire screens (§7).

## 5. Rendering

- `0x41e5f0/0x41e920/0x41e950/0x41e930` — bitmap object methods
  (lock/measure/alloc/register) used for all drawing.
- `0x41edb0` — `CreateDIBSection` (area allocation 8 bpp).
- `0x41f100` — blit final (`BitBlt`).
- **Blit rotated by quadrant** `0x4026f0` (4,962 bytes):
  Gets an angle in "game-grade," normalizes to `[-45, 315)`,
  decomposes in 90° quadrants (`this+0x94 + quadrante*4` = vector of
  4 pre-rotated bitmaps), and remaps pixels with
  `fptan/fsin/fcos/__ftol`. Used for **cue**.
- `0x402420` — angle of the bat: converts the direction into radians to the
  Blit system: `45.0 - rad * 180.0 / π`, and call `0x4026f0`.
- `0x402050` — draw the bat on the table (uses `newcue1` assets id 4000 and
  `newcuebl` id 4020) is a **caller** of `0x402420`.

## 6. Simulation (to port in T018/T019)

- `0x401650` — updates direction from a state vector
  (`fpatan(y/x)`, degrees, `__ftol`), compare with the previous direction
  (`this+0x94..0x9c`) and mark change in `this+0xa0`.
   Status in floats: `0x40/0x44/0x48` (components) etc.
- `0x4026f0` — see §5 (rotating trig).
- Large functions of pure logic (candidates to simulation and state):
  `0x41f350` (15.467 B), `0x426bb0` (8.516 B), `0x4230a0` (2.766 B),
  `0x416270` (2.312 B), `0x41d670` (1.989 B), `0x405780` (1.924 B),
  `0x432720` (1.854 B).

> Hypothesis to confirm in the T019 phase: the balls have position and velocity in
> floats and tick integrates with friction; ball animations
> (assets `ball0x0` id 3000+) are chosen by direction × speed.

## 7. Screens identified by resource anchor

| Address | Screen or content | Assets cited (id:name) |
|---|---|---|
| `0x410c20` | Menu + upload/save features | 5000 `menu`, 5005 `cijfers`, 5100 `menu8grn`, 5709 `letterss`, 5711 `fontdata`, 6800 `wedstrij`, 6810–6812 `uploadin`, 6820–6822 `saveflop` |
| `0x413460` | Menu buttons (4 states) | 5001 `menuoffu`, 5002 `menuoffh`, 5003 `menuonup`, 5004 `menuonhi` |
| `0x417580` | Hall of Fame | menu item + 5110 `hof8grnd`, 5710 `letters` |
| `0x4099d0` |  Table messages | 3350 `balwit`, 5010 `ballpock`, 5011 `blackbal`, 5012 `whitebal`, 5026 `foul` |
| `0x4094b0` | Mensagens alternadas | 3355 `baloranj`, 3365 `balpaars`, 5025 `opposite` |
| `0x4092a0` | Pause/Quit do menu | 5013 `pausegam`, 5014 `quitgame` |
| `0x402050` | Cue/mira | 4000 `newcue1`, 4020 `newcuebl` |

## 8. Audio

- `0x42f8f0` — player waveOut com pausa/retomada (`timeGetTime`,
  `waveOutPause/Restart/Write`).
- `0x42f9a0` — position of the song (`waveOutGetPosition`).
- `0x42a710`, `0x42f3e0` — suporte (mmio/RIFF).
- `0x42a450`, `0x42a570` — x87 sample conversions (6 ops each).

## 9. Configuration

- 5 functions use INI files and the registry (`GetPrivateProfileStringA` etc.):
  Game options, without writing in Windows directories beyond the INI of
  It's a game itself.

## 10. Navigating the catalog

1. `docs/decompilation/catalog/functions.csv` — Search for `msf_ids` for
    Find screens, by `apis` to find system, by `called_by` to climb on
   grafo.
2. `docs/decompilation/catalog/callgraph.json` — full graph of calls.
3. `docs/decompilation/catalog/clusters.json` — lists per paper detected.
4. To re-generate: `python scripts/analysis/scan_functions.py`
   (requires local decompilation in `_analysis/`).
