# Corpus Update — `f7e8a6a` → `f4e5f42` (standing authorization §5)

| Field | Value |
|---|---|
| Previous pin | `f7e8a6adf6aeebb2cccfbcb19fa9998e46cf7997` (v1.4, "Version 1.4, on nativeshvc 6.41.4") |
| Proposed / adopted pin | `f4e5f42038dc3b1c8fbc3a8276f394045cc90602` ("Draw the far world map with far less work, on nativeshvc 6.42") |
| Working tree | clean at adoption; no local changes discarded; no upstream files modified |
| Authorization | Owner §5 standing authorization for ordinary upstream synchronization |

## Delta

5 files, +107/−29: `docs/ct/native/BUILD.md`,
`native/ct/shaders/turned.shade`, `native/ct/src/system/main.c`
(one-line `picture_ground_start()` call),
`native/ct/src/video/picture.h` (one declaration),
`native/ct/src/video/picture_ground.c` (far world-map rendering
optimization). **No converter, assembly, dispatch-table, field,
event, or data file changed.**

## Impact assessment

- Research findings: unaffected (no inspected source changed).
- Verification assumptions: unaffected; analyzer output
  byte-identical against the new head; dispatch verification
  identical (782 entries, 0 mismatches).
- Format inventory: rebuilds byte-identically apart from the
  `_source` provenance commit; the `v1.4` tag remains on the
  ancestor `f7e8a6a`, and the rebuild now requires the tag to be
  an ancestor of HEAD rather than at HEAD.
- Historical evidence citing `f7e8a6a` is preserved as written.

## Verification re-run

ROM harness synthetic tests (34), aggregate ROM analysis
(deterministic), research-integrity validator (68 checks) and
its 40 regression tests — all pass at the new pin.
