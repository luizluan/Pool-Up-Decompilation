"""Build the catalog of decompiled Pool 'm Up functions.

Read the local analysis inputs and write reproducible reports under
`docs/decompilation/catalog/`.

Local inputs:
  _analysis/decompiled/functions/*.c   Ghidra pseudocode
  _analysis/pe-imports.json            PE import table
  _extracted/full/inventory.csv        MSF resource IDs and asset names

Tracked reports:
  functions.csv      function sizes, APIs, MSF IDs, strings, edges, and roles
  callgraph.json     callers and callees by address
  clusters.json      function addresses grouped by detected role

Usage:
  python scripts/analysis/scan_functions.py
"""

from __future__ import annotations

import csv
import json
import re
from collections import defaultdict
from pathlib import Path

# .../scripts/analysis/scan_functions.py -> Repository root
ROOT = Path(__file__).resolve().parents[2]
FUNCS_DIR = ROOT / "_analysis" / "decompiled" / "functions"
OUT_DIR = ROOT / "docs" / "decompilation" / "catalog"

# ---------------------------------------------------------------------------
# Loads PE import( API names) and MSF ids
# ---------------------------------------------------------------------------

imports_json = json.loads((ROOT / "_analysis" / "pe-imports.json").read_text(
    encoding="utf-8"))

api_dll: dict[str, str] = {}
for dll in imports_json["normalized_result"]["imports"]:
    for fn in dll["functions"]:
        if fn.get("name"):
            api_dll[fn["name"]] = dll["name"]

DLL_CLASS = {
    "USER32.dll": "ui",
    "GDI32.dll": "render",
    "WINMM.dll": "audio",
    "KERNEL32.dll": "system",
    "ADVAPI32.dll": "config",
    "SHELL32.dll": "shell",
    "WINSPOOL.DRV": "printing",
    "COMCTL32.dll": "ui",
}

# MSF (inventory.csv) resource IDs to recognize direct use in the code.
msf_ids: dict[int, dict] = {}
with (ROOT / "_extracted" / "full" / "inventory.csv").open(
        encoding="utf-8", newline="") as fh:
    for row in csv.DictReader(fh):
        msf_ids[int(row["id"])] = {
            "name": row["name"],
            "tag": row["tag"].strip(),
            "kind": row["exported"],
        }

# ---------------------------------------------------------------------------
# Extraction padros
# ---------------------------------------------------------------------------

RE_CALL = re.compile(r"\b(FUN_[0-9a-f]{8})\b")
RE_GLOBAL = re.compile(r"\b(DAT_[0-9a-f]{8}|PTR_[0-9a-f]{8}|uDAT_[0-9a-f]{8})\b")
RE_STRING = re.compile(r'"([^"\\\n]{2,120})"')
RE_HEXNUM = re.compile(r"\b0x([0-9a-fA-F]{3,6})\b")
RE_DECNUM = re.compile(r"(?<![\w.])(\d{2,5})(?![\w.])")
RE_WORD = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]{2,40})\b")

# Ignored Literals (common tamanhos/offsets that would pollute id map)
IGNORED_NUMS = {0, 1, 2, 4, 8, 16, 32, 64, 100, 128, 255, 256, 512, 1000, 1024,
                4096, 65535, 0xFFFF, 0xFFFFFFFF}


def strip_header(text: str) -> str:
    """ Remove the '// comment block ...' from the file head."""
    lines = text.splitlines()
    i = 0
    while i < len(lines) and lines[i].lstrip().startswith("//"):
        i += 1
    while i < len(lines) and not lines[i].strip():
        i += 1
    return "\n".join(lines[i:])


def fun_to_addr(name: str) -> str:
    """FUN_00413460 -> 0x413460 (same format as .c files)."""
    return f"0x{int(name[4:], 16):x}"


def classify(apis: set[str]) -> str:
    """Heuristic classification by the set of APIs called."""
    if not apis:
        return "logic (no API)"
    kinds = {DLL_CLASS.get(api_dll[a], "other") for a in apis}
    if kinds == {"audio"}:
        return "audio"
    if kinds == {"render"}:
        return "render (GDI)"
    if "render" in kinds or "ui" in kinds:
        return "ui/render"
    if kinds == {"system"}:
        return "runtime/crt"
    return "+".join(sorted(kinds))


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    functions: dict[str, dict] = {}
    callers: dict[str, set[str]] = defaultdict(set)

    for path in sorted(FUNCS_DIR.glob("*.c")):
        addr = path.stem  # ex.: 0x413460
        text = path.read_text(encoding="utf-8", errors="ignore")

        m_range = re.search(r"range:\s*(0x[0-9a-f]+)-(0x[0-9a-f]+)", text)
        size = 0
        if m_range:
            size = int(m_range.group(2), 16) - int(m_range.group(1), 16) + 1

        body = strip_header(text)

        calls = sorted({fun_to_addr(c) for c in set(RE_CALL.findall(body))})
        for c in calls:
            if c != addr:
                callers[c].add(addr)

        apis = sorted({t for t in RE_WORD.findall(body) if t in api_dll})
        globals_ = sorted(set(RE_GLOBAL.findall(body)))
        strings = sorted(set(RE_STRING.findall(body)))

        # MSF resource ids quoted literally (hex or decimal).
        ids: set[int] = set()
        for h in RE_HEXNUM.findall(body):
            v = int(h, 16)
            if v in msf_ids:
                ids.add(v)
        for d in RE_DECNUM.findall(body):
            v = int(d)
            if v in msf_ids and v not in IGNORED_NUMS:
                ids.add(v)

        functions[addr] = {
            "address": addr,
            "size": size,
            "calls": calls,
            "apis": apis,
            "globals": globals_,
            "strings": strings,
            "msf_ids": sorted(ids),
        }

    # Paper classification (clusters) beyond heuristics by API.
    for addr, fn in functions.items():
        api_set = set(fn["apis"])
        if {"PeekMessageA", "GetMessageA"} & api_set:
            fn["role"] = "message loop"
        elif {"CreateDIBSection", "BitBlt", "SetDIBColorTable"} & api_set:
            fn["role"] = "blit/palette"
        elif {"waveOutOpen", "waveOutWrite", "mmioOpenA"} & api_set:
            fn["role"] = "audio waveOut/mmio"
        elif {"GetPrivateProfileStringA", "WritePrivateProfileStringA",
              "RegOpenKeyExA"} & api_set:
            fn["role"] = "config (INI/registry)"
        elif {"GetKeyState", "MapVirtualKeyA"} & api_set:
            fn["role"] = "input (keyboard)"
        elif fn["msf_ids"]:
            fn["role"] = "uses MSF resources"
        else:
            fn["role"] = classify(api_set)

    # CSV
    with (OUT_DIR / "functions.csv").open("w", encoding="utf-8",
                                          newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["address", "size", "role", "called_by", "calls",
                    "apis", "msf_ids", "globals", "strings"])
        for addr, fn in sorted(functions.items()):
            w.writerow([
                addr,
                fn["size"],
                fn["role"],
                ";".join(sorted(callers.get(addr, ()))),
                ";".join(fn["calls"]),
                ";".join(fn["apis"]),
                ";".join(
                    f"{i}:{msf_ids[i]['name']}" for i in fn["msf_ids"]),
                ";".join(fn["globals"]),
                " | ".join(fn["strings"][:6]),
            ])

    # Callgraph
    (OUT_DIR / "callgraph.json").write_text(json.dumps(
        {a: {"calls": f["calls"], "called_by": sorted(callers.get(a, ()))}
         for a, f in functions.items()}, indent=1), encoding="utf-8")

    # Clusters
    clusters = defaultdict(list)
    for addr, fn in functions.items():
        clusters[fn["role"]].append(addr)
    (OUT_DIR / "clusters.json").write_text(json.dumps(
        {k: sorted(v) for k, v in sorted(clusters.items(),
                                         key=lambda kv: -len(kv[1]))},
        indent=1), encoding="utf-8")

    # Console summary
    print(f"functions: {len(functions)}")
    for role, addrs in sorted(clusters.items(), key=lambda kv: -len(kv[1])):
        print(f"  {role:24s} {len(addrs)}")
    print("\nmessage loop:",
          ", ".join(sorted(clusters.get("message loop", []))))
    print("audio:",
          ", ".join(sorted(clusters.get("audio waveOut/mmio", []))))
    print("blit/palette:",
          ", ".join(sorted(clusters.get("blit/palette", []))))
    print(f"\nreports written to: {OUT_DIR}")


if __name__ == "__main__":
    main()
