# Corpus Delta Audit — `CT@6d93df1` → `CT@f7e8a6a`

| Field | Value |
|---|---|
| Audit type | Bounded corpus delta audit (owner §1, R2 review) |
| From | `6d93df1` — tag `v1.3`, the research pin |
| To | `f7e8a6a` — tag `v1.4`, the new working HEAD |
| Cause | Owner-authorized external `git pull --ff` |
| Disposition | **No consequential incompatibility. `CT@f7e8a6a` adopted as the active research baseline.** |
| Historical citations | **Unchanged.** All existing findings continue to cite `CT@6d93df1`. |

## 1. Procedure established

The owner directed that future corpus updates follow this procedure rather than
silently moving the research baseline. **This document is that procedure, applied.**

1. Enumerate added, modified, renamed and deleted files.
2. Classify changes against the areas research depends on.
3. Test whether **unchanged** code is nonetheless re-interpreted by changed
   dependencies or callers.
4. Assess effects on findings, requirements, questions and verification activities.
5. Assess effects on unfinished packages.
6. Adopt or reject the new revision, and state the effect on citations.

## 2. Scale

**29 files changed, 893 insertions, 202 deletions.** By status: **2 added, 27
modified, 0 renamed, 0 deleted.**

| Area | Files |
|---|---:|
| `native/ct/**` (native port) | 21 |
| `docs/ct/**` (documentation) | 6 |
| `release/**` (version, publish script) | 2 |

## 3. The finding that matters most: the reconstruction is untouched

**Zero files changed under `src/ct/`, `asm/ct/`, `config/`, or `tools/`.**

| Research-critical area | Status |
|---|---|
| `src/ct/**` — the certified C reconstruction | **unchanged** |
| `asm/ct/**` — the verified assembly | **unchanged** |
| `config/ct/**` — ROM/RAM/dispatch definitions | **unchanged** |
| `tools/ct/**`, `tools/common/**` — conversion tooling | **unchanged** |

Every package recovered so far rests on `src/ct/` and `asm/ct/`. **None of it moved.**

### Verified by content, not only by path

Path-level identity is necessary but not sufficient — the owner directed me to
examine changed dependencies and callers. Three content-level checks:

**Check A — no arithmetic, RNG or damage expression changed anywhere in the diff:**

```
git diff 6d93df1..f7e8a6a | grep -iE "dividend|divisor|product_high|multiply|
    divide|random_between|draw_place|evasion|accuracy"
→ no matches
```

**Check B — no scheduling, interrupt or script-state expression changed:**

```
... | grep -iE "script_level|saved_script|countdown|scanline|frame_ready|HVBJOY"
→ no matches
```

**Check C — no ROM config or data table changed:** `config/`, `src/`, `asm/`,
`tools/` all report no diff.

**All three negative results hold.** No unchanged code is re-interpreted by this
delta, because nothing a package depends on changed and no arithmetic-adjacent line
moved.

## 4. Area-by-area assessment

### 4.1 Native port behaviour — 21 files

Three unrelated clusters:

| Cluster | Files | Effect on research |
|---|---|---|
| **Cinematics / Neural Engine** | `movie*.c/.h/.m`, +2 new files (`movie_neural.h/.m`) | None. Cinematics are `PKG-CINEMA`, not started. |
| **Touch input** | `field_touch.c`, `input/touch*.{c,h}`, `pause_panel.c` | None. Input plumbing. |
| **Battle-picture hands** | `btlgfx/menu_hands.c`, `btlgfx_menus.h` | None. See 4.2. |

**The two changed `field/` files are culled and drawn, not simulated.**
`object_shown.c` adds an `AWAY = 0xFF` culling case for objects put away on a tile
no original screen reaches — a *picture* decision. `field_touch.c` adds touch input.
Neither touches simulation state.

**New native-port dependencies:** `-framework CoreML` and `-framework CoreVideo`,
plus `-fobjc-arc` on the new file. These are **native-port build dependencies only**.
They do not affect the reconstruction, and nativeshvc/Gorgon Ritcher dependency rules
are untouched. Worth noting because it is the first Apple-ML dependency in the port.

### 4.2 `menu_hands.c` — a real behaviour change, in the right place

`ORIGINAL_BUGS.md` changed its `menu_hands.c` row:

- **was:** *"For a group of targets there were hands for the first six only"*
- **now:** *"Every one has a hand. The first one's stands still and the…"*

This is a **native-port fix to a target-selection display bug**, not a change to
battle logic. It sits in `btlgfx/` — the graphics-services area, which `GR-R1-012`
established as `BattleGfxService`, display-only, separate from battle logic.

**No effect on any requirement.** Recorded because it is the one place where upstream
changed documented behaviour, and it is exactly the kind of change R2 must notice
rather than miss.

### 4.3 Documentation — 6 files

| File | Effect |
|---|---|
| `ORIGINAL_BUGS.md` | 1 line changed (the hands row). **Cited line `:117` verified identical at both commits; total line count 201 at both.** |
| `BUILD.md`, `MOVIES.md`, `PAUSE.md`, `TOUCH.md`, `areas/btlgfx_lots.md` | Native-port build/feature docs |

**My `ORIGINAL_BUGS.md:117` citation is stable.** Verified directly rather than
assumed, because the file did change.

### 4.4 Licensing and provenance — unchanged

**No `LICENSE`, `NOTICE`, `README` or provenance file changed.** The licensing
position recorded in `GR-R0-007` (CC0 root, ambiguous for reconstructed source) is
unaffected.

**No binary files added.** Largest additions are text: `movie_neural.m` (376 lines),
`movie_net.c` (+205/−65). The new header's weights are *"the graph's (movie_gpu.m)"*
— derived in-source, not third-party model data.

### 4.5 Verification tooling — changed, but not the tooling I rely on

`native/ct/tests/movie_playback.sh` and `movie_quality.c` changed — **cinematic
playback tests only.**

The verification apparatus my findings depend on is unchanged:

- the C↔asm equivalence checker,
- `check_state.py`,
- the routine-count reconciliation in `GR-R0-001`.

**No reported verification result changed**, because none of the tooling that produced
them changed.

### 4.6 Release metadata

`release/VERSION` (v1.3 → v1.4) and `release/publish.sh`. Packaging only.

## 5. Effects on existing research

| Item | Effect |
|---|---|
| `GR-R0-001`…`014` | None. Routine counts and inventory rest on untouched areas. |
| `GR-R1-001`…`018` | None. All cite `src/ct/`, `asm/ct/`, `config/`, or `native/ct/PLAN.md` — none changed except `ORIGINAL_BUGS.md:117`, which is stable. |
| `PKG-RNG`, `PKG-TIMING`, `PKG-EVENT` | None. Cite only `src/ct/field/**`, `src/ct/battle/**`, `src/ct/system/**` — all unchanged. |
| `PKG-BFORM`, `PKG-HIT` | None. Cite `battle_arithmetic.c`, `hit_chance.c`, `attack_strength.c`, `damage_lists.c` — all byte-identical. |
| **Q23 / defect disposition** | None. Assigned to R6 as directed. |
| **VER-001…042** | None re-scored. **VER-012's blocker stands** — `save_files.c` unchanged, so the cartridge-resident save-block list is still absent. |
| REQ identifiers | All remain valid. **No identifier renumbered.** |

### One forward-looking note

`PKG-CINEMA` was **not started** at the time this note was written, and the cinematic area is where this delta landed. **It has since been completed** (`9f7ea28`); this line is retained as a record of the delta's timing, not of current state.
When that package begins it must be researched against **`f7e8a6a`**, because that is
where the current native-port cinematics live — and it must note that upstream now
has a Neural Engine path the `6d93df1` pin does not. Recorded so the transition is not
invisible when the package opens.

## 6. Citation policy

**Historical citations to `CT@6d93df1` are preserved.** Per the owner's direction,
commit identifiers were **not** mechanically replaced throughout existing research.

The rule going forward:

- **New** findings cite `CT@f7e8a6a`.
- **Existing** findings keep `CT@6d93df1` and remain accurate, because every file they
  cite is byte-identical at both revisions.
- A future finding that *revisits* an existing one cites whichever commit it inspected
  and says so.

**Both revisions are therefore load-bearing documents.** A reader following a
`6d93df1` citation must resolve it against that commit, not the working tree. The
README now states this.

## 7. Adoption

**`CT@f7e8a6a` is adopted as the active research baseline.**

Grounds:

1. The reconstruction, assembly, config and tooling — everything research depends on —
   are byte-identical.
2. No arithmetic, RNG, scheduling or damage expression changed anywhere in the diff.
3. No cited line moved.
4. No licensing or provenance position changed.
5. No verification result changed.
6. The delta is additive and confined to native-port features research has not begun.

**No incompatibility identified.** The transition is safe and is recorded here rather
than applied silently.

## 8. Standing rule for future updates

Per the owner's §1: **a corpus update is not adopted by moving the baseline.** It is
adopted by this kind of bounded audit, which must establish what changed, what did
not, and whether unchanged code is re-interpreted by changed callers. Only then may
the revision become active, and only with the citation policy of §6 applied.