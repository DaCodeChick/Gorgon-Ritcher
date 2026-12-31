# Corpus Update — `f4e5f42` → `21d4d3d` (standing authorization §5)

| Field | Value |
|---|---|
| Corpus | `chronotrigger` primary research corpus |
| Previous pin | `f4e5f42038dc3b1c8fbc3a8276f394045cc90602` (v1.4 ancestor `f7e8a6a`) |
| Adopted pin | `21d4d3d294a559fdac7b7f01661db0d1b462fdd7` |
| Branch / worktree | `main`, clean at inspection; no local changes |
| Release identity | `v1.5` tag at parent `70c62904e2cd79236cf8fafd28e777d198f9ce31`; HEAD is one documentation commit after the tag |
| Authorization | Owner §3 standing corpus-maintenance authorization |
| Disposition | **Adopted; no research finding or verification assumption is affected** |

## Delta

Two commits, three files, +8/−1 lines:

| File | Change |
|---|---|
| `release/VERSION` | `1.4` → `1.5` |
| `release/publish.sh` | Release-note text for 1.5; no executable logic change |
| `README.md` | Two added lines (an asset link and image); no technical content |

No file under `native/`, `tools/`, `src/`, `asm/`, or `config/` changed. The
diff for those paths is empty. The converter, reconstructed game source,
assembly, dispatch data, and native port code are byte-identical to the
previous pin.

## Impact assessment

- **Research findings:** unaffected. Every prior citation remains valid
  against the commit it names. Historical `CT@f7e8a6a` and `CT@f4e5f42`
  citations are preserved as written.
- **Converter behavior:** unchanged.
- **Reconstructed game behavior:** unchanged.
- **Native presentation / platform integration:** unchanged at this pin.
  The release-note text states that version 1.5 is built on nativeshvc
  6.43.0. That is an upstream claim, not a change in this corpus's engine
  code.
- **Verification assumptions:** the active corpus pin moves to `21d4d3d`.
  The field-script analyzer's converter symbol inputs are unchanged, so
  its output is expected to be byte-identical; this was re-run and checked.
- **Format inventory:** provenance changes (`commit` → `21d4d3d`, tag →
  `v1.5`); all derived counts are unchanged because the converter is
  untouched.
- **Provenance tooling:** `verification/research-integrity/` pins updated
  from `f4e5f42` / `v1.4` to `21d4d3d` / `v1.5`. The rebuild accepts a
  release tag that is an ancestor of HEAD, which holds here.

## Verification re-run at the new pin

- ROM harness synthetic tests: 34 pass.
- Field-script analyzer: completes; output compared across two runs at the
  new pin (see R4 closure audit for recorded results).
- Research-integrity inventory rebuilt; validator and regression tests
  re-run after the pin update.
