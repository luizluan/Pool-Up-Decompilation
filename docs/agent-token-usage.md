# Measuring Agent Token Usage

This note explains how to measure the context that coding agents consume in this repository. No agent loads it automatically.

## Baseline (2026-12-12, Claude Code desktop, Opus, 400k window)

Fresh-session context, measured by the app's context breakdown:

| Category | Tokens |
| --- | ---: |
| MCP tools (app and account connectors) | 22,650 |
| System tools | 17,566 |
| System prompt | 11,582 |
| Skills (account-level) | 6,008 |
| MCP server instructions | 2,845 |
| `AGENTS.md` (3.1 KB, after the reading triggers were added) | about 800 |
| Memory files | 0 |

That totals about 61k tokens. Repository instructions account for less than 2% of it, so connectors and skills are the main levers.

Transcript telemetry before the change came from one session with 4 requests. The first request carried about 67k context tokens, and requests averaged about 70k tokens in total, almost all of it cache reads. There was 1 compaction boundary. Auto-compaction starts at 92% of the window.

## Repeatable measurement

1. Start a fresh session in this folder and send one trivial prompt.
2. In Claude Code, run `/context`. In the desktop app, ask the agent for its context usage (`get_usage`). Record each category.
3. After a working session, summarize its transcript:

```powershell
$d = "$env:USERPROFILE\.claude\projects\C--Users-Luiz-Luan-sources-Pool-Up-Decompilation"
Get-ChildItem $d -Filter *.jsonl | ForEach-Object {
  $seen = @{}; $n = 0; $in = 0; $cr = 0; $cw = 0; $out = 0; $comp = 0; $first = $null
  foreach ($l in [IO.File]::ReadLines($_.FullName)) {
    if ($l -match '"compact_boundary"') { $comp++ }
    if ($l -notmatch '"usage"') { continue }
    $o = $l | ConvertFrom-Json; $u = $o.message.usage
    if (-not $u -or $seen[$o.message.id]) { continue }
    $seen[$o.message.id] = 1; $n++
    $in += $u.input_tokens; $cr += $u.cache_read_input_tokens; $cw += $u.cache_creation_input_tokens; $out += $u.output_tokens
    if ($null -eq $first) { $first = $u.input_tokens + $u.cache_read_input_tokens + $u.cache_creation_input_tokens }
  }
  "{0}: requests={1} input={2} cacheRead={3} cacheWrite={4} output={5} compactions={6} firstCtx={7} avgPerReq={8:N0}" -f `
    $_.Name, $n, $in, $cr, $cw, $out, $comp, $first, (($in + $cr + $cw + $out) / [math]::Max($n, 1))
}
```

Compare `firstCtx` (fixed overhead) and `avgPerReq` across sessions that do similar work. Treat a change as measured only when both the before and after numbers come from real sessions.
