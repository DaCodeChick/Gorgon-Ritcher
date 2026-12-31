# ROM-backed research harnesses (US only)

Independently authored, read-only research-support tools for the pinned
US ROM (`de5822f4f2f7a55acb8926d4c0eaa63d5d989312`, 4,194,304 bytes).
These are **not** the upstream converter, do not execute any corpus
code, and do not execute the original game.  Results are E4
ROM-content evidence about data, never S4 runtime evidence.

## Contents

| File | Role |
|---|---|
| `romlib.py` | Checked canonical-address reads, header/checksum validation, bounded decompression, asm `%at` symbol and dispatch-table parsing, field-event instruction-length and static-reachability traversal |
| `test_romlib.py` | 23 synthetic tests (hand-built compressed blocks and scripts; no ROM read) |
| `analyze_field_scripts.py` | Aggregate-only analysis of the 513-entry field-script pointer table, dispatch tables, and the 26 US dialogue lists |

## Rules

- ROM opened read-only; SHA-1 checked before any analysis.
- Canonical HiROM addresses only (`0xC00000`–`0xC00000+len`); mirrored
  addresses and bank-relative low halves are rejected, not reinterpreted.
- Decompression is bounded (output, parts, strictly increasing part
  ends, back-reference distance within output produced so far) and
  requires a terminating zero-item boundary group.
- Traversal decodes only instruction boundaries reached from function
  entry points.  Unknown command bytes (the 32 `EventUnusedCommand`
  ids) are recorded, never assigned a guessed length.  A visited set
  guarantees termination on cyclic control flow.
- Output is aggregate counts only: no script bytes, dialogue text,
  graphics, audio, or raw dispatch tables are printed or written.
- Synthetic tests must pass before shipped-data results are relied on.

## Reproduce

```bash
python3 -m unittest discover -s verification/rom -p 'test_*.py'
timeout 120 python3 verification/rom/analyze_field_scripts.py \
    --rom "/path/to/Chrono Trigger (USA).sfc" \
    --corpus /path/to/chronotrigger --out /tmp/rom-report.json
```

The corpus path must be at the active baseline `21d4d3d` (v1.5).  The JSON
report is a transient artefact; the research record cites only its
aggregate figures.

## What this does not prove

Static reachability from entry points is not gameplay reachability.
A command seen by traversal may never execute in play; a command not
seen may be used by the game's own scripts, by non-candidate script
blocks, or by a path the traversal models as terminal (notably
`$FF` scene handovers below `$90`).  Compression statistics for
field scripts do not generalise to other content domains.
