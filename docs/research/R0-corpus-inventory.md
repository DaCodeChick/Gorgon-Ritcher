# R0 — Corpus Preservation and Inventory

| Field | Value |
|---|---|
| Phase | R0 — Corpus preservation and inventory |
| Status | **Closed — owner disposition received** |
| Disposition | **CONDITIONAL PASS — accepted by owner** |
| Owner decisions | OD-R0-01 … OD-R0-05 (§8) |
| Reference corpus | `CT@6d93df1` — commit `6d93df15b912eeabc3578f2ea8a1f65c8b05f310`, tag `v1.3` |
| Project workspace | `477931c6987d155d6198d0f6c7ee947ee490acce`, branch `main` |
| Investigation date | 2026-12-29 |
| Method | Direct inspection of the existing local checkout. Read-only throughout. |

## Disposition summary

**CONDITIONAL PASS.** The corpus is present, complete, internally consistent,
unmodified, and sufficient for source-level research into R1 and R2 without any
external material.

The condition is narrow and specific: **the corpus cannot be executed or
verified locally**, because two external dependencies are absent
(`GR-R0-005`, `GR-R0-006`). Every claim in this document about *behaviour* is
therefore source-derived from the reconstruction, never reproduced. R1 can begin
immediately; R3 verification and any independent confirmation of upstream
equivalence claims are blocked until the owner supplies the reference ROMs.

No blocker prevents beginning R1. Two blockers require owner intervention
before verification-dependent work: `GR-R0-005` (reference ROMs) and
`GR-R0-006` (nativeshvc).

---

## 1. Corpus identity and provenance

### GR-R0-001 — Corpus revision, origin and working-tree state

**Classification:** `ESTABLISHED` · **Confidence:** high

The local checkout at `~/Documents/GitHub/chronotrigger` is a clone of
`https://github.com/jeff-strutb/chronotrigger.git`, verified via
`git remote get-url origin`.

| Property | Value |
|---|---|
| Branch | `main`, tracking `origin/main` |
| HEAD commit | `6d93df15b912eeabc3578f2ea8a1f65c8b05f310` |
| HEAD tree | `236b446fc93a645dca78ef5bc6871029238cd888` |
| HEAD subject | `Version 1.3, on nativeshvc 6.41.1` |
| Author / date | Jeffrey Wilbur `<jeff@strutb.com>`, 2026-12-29 01:57:16 -0700 |
| Parent | `e2ed2921e70d7f44a6403c886b681fdf4f49ffbf` |
| Commit count | 42 |
| Working tree | Clean. No modified, staged, untracked, or ignored files. |
| Stash | Empty |
| Submodules | None |
| Sync with remote | `0 0` (not ahead, not behind) |
| Tags | `v1.0` `62fd5bc`, `v1.1` `367d40a`, `v1.2` `b770386`, `v1.3` `6d93df1` |
| `release/VERSION` | `1.3` |

`v1.3` resolves to HEAD exactly (`git rev-list -n1 v1.3` returns the HEAD
commit; all four tags are lightweight commit objects, not annotated tags).

**Preservation evidence.** All corpus inspection used `GIT_OPTIONAL_LOCKS=0`,
which suppresses the opportunistic index refresh that plain `git status`
performs. No corpus file was written, no branch was switched, no fetch, pull, or
reset was performed, and no corpus tool was executed. The working tree was
re-checked at the end of the phase and remained clean.

**Implication.** `6d93df1` is a valid, citable research pin. All paths in this
document resolve against it.

---

## 2. Corpus inventory

### GR-R0-002 — Inventory of tracked content

**Classification:** `ESTABLISHED` · **Confidence:** high

1,927 tracked files, 61 MB total (24 MB of which is `.git`). Counts are from
`git ls-files`.

| Path | Files | Content |
|---|---:|---|
| `native/` | 888 | Native remaster: C sources, shaders, models, localization, converters, setup code, tests |
| `src/` | 426 | C decompilation (`src/ct/`), 127,759 lines |
| `asm/` | 425 | Assembly decompilation (`asm/ct/`): 422 `.asm` + 3 `.inc`, 179,733 lines |
| `config/` | 67 | Machine-readable tables: RAM/ROM names, jump tables, entry points, non-code regions |
| `docs/` | 65 | Standard, writing guide, sound driver, native design docs, per-area docs, images |
| `tools/` | 31 | ROM reader, code map, version matching, build, equivalence check, progress |
| `release/` | 19 | Platform build/publish scripts, Android/iOS/Windows/Linux packaging |
| root | 4 | `README.md`, `LICENSE`, `.gitignore`, `setup.sh` |

Tracked file extensions: 988 `.c`, 422 `.asm`, 167 `.h`, 138 `.py`, 67 `.csv`,
53 `.md`, 36 `.txt`, 15 `.png`, 8 `.sh`, remainder few-of-each.

#### Decompile areas

Both decompilations share one area taxonomy (`STANDARD.md` §5, filed by
responsibility, never by address). Files per area are identical between `src/ct`
and `asm/ct`, confirming the two are kept in step:

| Area | `src/ct` files | `asm/ct` files | `@routine` headers in C | Meaning |
|---|---:|---:|---:|---|
| `field` | 89 | 89 | 803 | Maps, characters, event engine, main loop |
| `btlgfx` | 87 | 87 | 877 | Battle display, menus, animation scripts |
| `world` | 59 | 59 | 650 | World map, Epoch, text windows |
| `battle` | 57 | 57 | 447 | Battle loop, turns, enemy scripts, damage |
| `menu` | 55 | 55 | 633 | Menus, shops, name entry, saves |
| `scene` | 37 | 37 | 333 | Packed scene program (runs from work RAM) |
| `system` | 12 | 12 | 69 | Unpacking, scene loader |
| `sound` | 6 | 6 | 175 | S-CPU sound side + SPC700 driver |
| `include` | 6 | 2 | 0 | `ct.h`, `hw.h`, `machine.h`, `ram.h`, `rom.h`, `routines.h` |
| **Total** | **426** | **425** | **3,987** | |

`src/ct/sound` splits into 5 top-level files plus a `driver/` subdirectory;
`sound/driver` alone holds 152 `@routine` headers (the SPC700 program).

#### Native remaster areas

`native/ct/src` has a different, larger decomposition (13 directories),
reflecting the remaster's own architecture rather than the original's:

`battle` 60, `btlgfx` 99, `data` 79, `field` 90, `input` 15, `menu` 65,
`movie` 14, `pause` 8, `scene` 39, `sound` 10, `system` 23, `video` 12,
`world` 68. Native C/H totals 138,446 lines.

`native/ct` also contains `assets/` (empty except `.gitkeep` and a local
`.gitignore`), `compute/` (5 files: `network.c/h`, `direct3d.c`, `vulkan.c`,
`movie.hlsl`), `models/` (`c96.bin` 1.9 MB, `c160.bin` 5.0 MB), `shaders/` (2),
`localization/` (36 files: 34 `.txt`, `manifest.json` with 5,895 entries,
`STYLE.md`), `setup/` (110 files), `tests/` (7 files), `tools/` (convert +
movies), `icon/`, and `CMakeLists.txt`.

**Implication.** The `src`/`asm` area split gives R1 a ready-made subsystem
index for the original. The `native/ct/src` split is *not* a faithful mirror —
`data`, `input`, `pause`, `video`, `movie` have no counterpart in the original's
taxonomy. R1 must treat the native layout as a separate architecture, not as a
relabelled copy of the original's.

---

### GR-R0-003 — Configuration tables as a research index

**Classification:** `ESTABLISHED` · **Confidence:** high

`config/ct/` is 67 files of CSV, and is the most directly useful entry point in
the corpus for R2, because it names the game's state in game terms rather than
addresses.

RAM tables (`config/ct/ram/`, 3,281 lines total) — one per area, columns
`us,type,count,name,meaning`:

| File | Lines |
|---|---:|
| `btlgfx.csv` | 996 |
| `field.csv` | 664 |
| `menu.csv` | 413 |
| `scene.csv` | 378 |
| `battle.csv` | 363 |
| `world.csv` | 280 |
| `common.csv` | 118 |
| `system.csv` | 30 |
| `sound.csv` | 30 |
| `jp.csv` | 9 |

ROM tables (`config/ct/rom/common.csv`) name cartridge data with semantics —
e.g. `C0F800,s8,256,sine_table,"a sine, 256 steps to the round, 127 at the
highest"`; `C0FE00,u8,256,random_numbers,"every number from 0 to 255 in a mixed
order"`; `C1FFFF,u8,1,test_button_switch`. SPC tables live in `config/ct/spc/`
(9 files).

Structural CSVs at `config/ct/` top level include `parts.csv` (which bank
ranges belong to which area), `banks.csv`, `dispatch.csv`, `divisions.csv`,
`overlays.csv` (the work-RAM-resident program), `patched.csv` (self-modifying
scene instructions), `not_code_*.csv` (regions that are data, not code),
`seeds_*.csv` and `tables_*.csv` (per-area pointer seeds and table locations),
`vectors.csv`, `starts.csv` (interrupt entry points), `odd_ops.csv`,
`stack_bugs.csv`, and `indirect_*.csv`.

**Implication.** `config/ct/ram/*.csv` and `config/ct/rom/common.csv` together
are a semantic index of the original's entire state space, already classified by
area with prose meaning per field. R2 should be organised around these rather
than around source files, using the CSVs to scope each subsystem and the source
to recover its behaviour.

Note `patched.csv` and `overlays.csv` mark the scene program as self-modifying
code running from work RAM. This is hardware mechanism, but it implies the
scene program's *observable* behaviour may differ from its static bytes — R2 must
not read the packed scene program as if it were the executing program.

---

## 3. Completeness and consistency of the corpus's own claims

### GR-R0-004 — Upstream completion claims, and independent partial reconciliation

**Classification:** `SOURCE-DERIVED` · **Confidence:** high (for the arithmetic
reconciliation); the underlying behavioural claims remain unverified locally

The README reports, under `<!-- progress:start -->`:

- M1 100.0%, M2 100.0% of 548,063 bytes of code, both versions, sound driver
  counted once, unreachable code included.
- US 277,163 / 277,163 B; JP 277,443 / 277,443 B.
- Both ROM images rebuild with **0 differing bytes**.
- Routines certified: **3,825 of 3,825** (US) and 3,820 of 3,820 (JP), plus
  152 of 152 in the sound driver.
- Instructions the check ran, sound driver aside: **124,908 of 125,940** (US),
  with **70 routines having instructions that never ran**; JP 125,034 of
  126,059, 66 routines.

**Independent reconciliation performed in R0.** Counting `@routine` headers
directly in `src/ct`:

```
3,987  total @routine headers in src/ct (all .c)
 -152  in src/ct/sound/driver (SPC700)
= 3,835  main 65816 routines
  -10   tagged @routine_jp (Japanese-only)
= 3,825  US routines — matches the README's "3,825 of 3,825" exactly
```

The 152 SPC700 count matches the README exactly, and the JP-only count is real
(`@routine_jp C2:58A4 TextNewLineIndentedJapan`, `C2:E3DE MenuNameScroll`,
`C2:B18E MenuItemHealMembersJp`, and 7 more). This is an exact three-way
reconciliation of the corpus's headline routine counts against its own source.

**What this does and does not establish.** It establishes that the source tree
contains the number of routines claimed, and that the corpus is internally
consistent about its own scope. It does **not** establish that any routine is
correct, byte-exact, or behaviour-equivalent. Those claims rest on
`tools/ct/build.py` and `tools/ct/equiv.py`, neither of which can run here
(`GR-R0-005`).

**Upstream's own stated limits.** The README and `STANDARD.md` §6 are
notably candid, and R0 preserves them verbatim in substance:

> "This is a lot of testing, but it isn't a mathematical proof. The states are
> made up and don't come from recorded gameplay, reads aren't compared one by
> one, and some instructions are never reached... When I break routines on
> purpose with `--plant`, a small number of those breaks go unnoticed."

Concretely, from `STANDARD.md` §6 and the README:

- Equivalence states are **synthetic**, not recorded from gameplay.
- **Reads are not compared individually.** A missing or misplaced read shows
  only if it changes something. `STANDARD.md` §3 adds that the C "in places
  still keeps in a variable what the original reads again."
- The `--linked` pass (C calling C) used up to 200 random states per routine for
  the US version, versus 1,500 for the standalone pass.
- Non-returning or over-long routines are compared only by their first 3,000
  writes.
- Certification is per-source-revision and per-version: "Certified in one
  version is not certified in the other."
- `STANDARD.md` §1: where assembly and C disagree, "the assembly and the ROM are
  right" — the C is subordinate by construction.
- Excluded-state rules are hand-written in `tools/ct/equiv/host.c` (62 KB), i.e.
  the check's reach is bounded by manual exclusions.
- "A check that cannot fail proves nothing" is honoured by `--plant`, which
  knowingly misses some planted faults.

**Implication for R1–R3.** Per the mandate §4, passing a finite collection of
equivalence tests is not proof of behavioural equivalence. R1 must record these
limits alongside the claims. Practically: the **assembly** reconstruction is the
strongest available evidence about original behaviour, and the **C** is one
level weaker — weaker specifically on read ordering and read side effects, which
matters for any timing- or RNG-sensitive subsystem (battle random, `C1FFFF`
test switch, the work-RAM RNG tables at `C0FE00`). R0 flags RNG and timing
recovery as areas where the C reconstruction's stated weakness is most likely to
bite.

---

### GR-R0-005 — BLOCKER: reference ROMs are absent

**Classification:** `ESTABLISHED` · **Confidence:** high · **Owner action required**

Neither reference ROM is present. `references/` does not exist; no `*.sfc` or
`*.smc` exists anywhere in the checkout. They are excluded from version control
by `.gitignore` (`references/`, `*.sfc`, `*.smc`, `*.SFC`, `*.SMC`) — by design,
so this is expected, not corruption.

Required, per `tools/ct/rom.py` and `native/ct/tools/convert/cartridge.py`
(both pin the same two SHA-1s), and `setup.sh`:

| File | SHA-1 | Size |
|---|---|---|
| `references/Chrono Trigger (USA).sfc` | `de5822f4f2f7a55acb8926d4c0eaa63d5d989312` | 4,194,304 |
| `references/Chrono Trigger (Japan).sfc` | `a82f0fba9bb111ffd0a878853a4563917d9b67bb` | 4,194,304 |

Both loaders hard-fail on mismatch (`raise SystemExit('rom.py: %s is not the
pinned dump')`), so only these exact dumps are accepted. They are copier-header-
less dumps.

Two further optional inputs are referenced by the native game and are also
absent: a **PlayStation disc** (cinematics, `native/ct/tools/convert/movies.py`)
and a **DS cartridge** (restored script, `convert/restored/ds.py`).

**Impact.** 13 of 28 `tools/ct` modules are ROM-dependent, statically identified
by inspection of ROM-reading calls: `analysis.py`, `build.py`, `codemap.py`,
`equiv.py`, `explore.py`, `forms.py`, `names.py`, `rom.py`, `spcbuild.py`,
`spcemit.py`, `spcequiv.py`, `spcmap.py`, `stackpar.py`. Consequently **not
locally runnable**:

- `tools/ct/build.py` — the byte-exact ROM rebuild claim.
- `tools/ct/equiv.py` — the entire C-vs-assembly certification.
- `tools/ct/spcbuild.py`, `spcequiv.py` — sound driver verification.
- `tools/ct/progress.py` — regeneration of README numbers.
- `native/ct/tools/convert.py` — the entire ROM conversion pipeline.
- `./setup.sh` — fails at its first step (`roms`).

**What remains fully available without the ROMs.** All 1,927 tracked files:
both decompilations, all config tables, all documentation, all native source,
and all converter *source code*. The corpus is designed so that ROM data lives
only in the user's own cartridge and is `incbin`'d at build time
(`STANDARD.md` §2: "Data stays in the ROM"). Research into code, algorithms,
data layout, and documented behaviour is therefore **unaffected**. Only
*execution* and *data extraction* are blocked.

**Disposition effect.** This is the sole reason R0 is CONDITIONAL PASS rather
than PASS.

---

### GR-R0-006 — BLOCKER: nativeshvc engine is absent

**Classification:** `ESTABLISHED` · **Confidence:** high · **Owner action required**

`native/ct` is not a standalone program. `native/ct/CMakeLists.txt:4` sets
`NSHVC_ROOT` to `${CMAKE_CURRENT_SOURCE_DIR}/../../../nativeshvc`, then
`add_subdirectory(${NSHVC_ROOT} nshvc)` and
`include(${NSHVC_ROOT}/cmake/NshvcGame.cmake)` (lines 21–22).

`~/Documents/GitHub/nativeshvc` does not exist. Other references:
`native/ct/tools/check_state.py:20` (`NSHVC_ROOT` env or `../../nativeshvc`),
`native/ct/tools/movies/kit.py:19`, `native/ct/tests/*.sh`, and
`release/build.sh:67`. `docs/ct/native/BUILD.md:3` states the checkout is
expected beside this one, "in version" 6.41.1 (matching the HEAD commit subject).

**Impact.** The native remaster cannot be built or run. Its source remains fully
readable, which is what R1 needs. Reading `native/ct` as *evidence of original
behaviour* is still valid; reproducing its runtime behaviour is not.

**Relevance to Gorgon Ritcher.** nativeshvc is upstream's own answer to the
question this project is asking, and it is explicitly a *SNES-oriented*
abstraction layer: per the README, it "provides what the SNES provided, like the
graphics, sound and input, but does it natively." Under mandate §3.1 that is
precisely the category to study and then not inherit. R1 should audit it as
evidence of what a native port retained from the hardware model. Because it is
absent, that audit is limited to what `native/ct` and the docs reveal about its
API (`nshvc/nshvc.h`, `NSHVC_RENDER` backends metal/vulkan/d3d11/d3d12).

---

## 4. Licensing and provenance

### GR-R0-007 — The corpus's licensing position

**Classification:** `ESTABLISHED` (as to what the documents say) · **Confidence:** high
The legal conclusion is **`UNRESOLVED`** and belongs to the owner.

The root `LICENSE` is **CC0 1.0 Universal** (661 lines, the standard CC0 text;
`shasum -a 256` prefix `8486a10c4393cee1`). Read in isolation, that would place
everything in the repository in the public domain.

The README contradicts that reading for the game code, and is explicit:

> "**I claim no ownership whatsoever of the decompiled source code.** *Chrono
> Trigger*, its code and its assets belong to their rights holders. The assembly
> and C here are a reconstruction of their work, so they aren't mine to own,
> license or give away."

and:

> "The tools are my own work, and I've dedicated them to the public domain under
> CC0 1.0 Universal."

There is **no** `NOTICE`, `COPYING`, `AUTHORS`, or per-directory license file
anywhere in the corpus (verified by search). The only in-source license text in
the entire native tree is one file, `native/ct/src/movie/movie_net_weights.h`,
which carries an **MIT** notice:

> Copyright (c) 2024 João Chrisóstomo — ArtCNN C4F16 DS,
> `https://github.com/Artoriuz/ArtCNN`, retrained by upstream on the game's own
> movies to approximate Real-ESRGAN's `realesr-general-x4v3`, "of which nothing
> is in here".

The `c96.bin` / `c160.bin` model files are the embedded serialised form of those
weights (`native/ct/compute/network.c` embeds them via `.incbin`).

**The resulting position, stated carefully.** A blanket CC0 `LICENSE` sits in a
repository whose README disclaims ownership of its largest and most important
contents. The author's evident intent — tools CC0, reconstructed game code not
theirs to license — is coherent and stated plainly, but the repository does not
implement that distinction in a machine-readable or per-path way. Any consumer
reading only `LICENSE` would reach the wrong conclusion.

**Implication for Gorgon Ritcher (AGPL-3.0).** Per mandate §7:

- Do **not** treat the corpus's CC0 designation as covering `asm/ct/`,
  `src/ct/`, or `native/ct/src/`. Those are reconstructions of Square's work.
- Do **not** copy upstream reconstructed game source into this repository.
- Do **not** assume architectural separation or rewriting alone establishes legal
  independence.
- Tools under `tools/ct/`, `tools/common/`, and the Python converters are the
  author's own work under CC0 and are the clearly reusable portion — though
  R3 should note that upstream's converters encode *data-format knowledge*, so
  reading them is research even where copying code is not.
- **Owner decision required** on the reuse boundary before R3 selects any
  native content format informed by upstream's `pack.py`. Recorded as
  `GR-R0-013`.

### GR-R0-008 — Upstream provenance hygiene obligations

**Classification:** `ESTABLISHED` · **Confidence:** high

The corpus enforces its own provenance discipline via git hooks
(`.githooks/pre-commit`, `.githooks/commit-msg`, installed by
`tools/common/install_hooks.py`), running two checkers on every commit:

- `tools/common/filing.py` — rejects routines lacking a full header, files named
  after an address, raw addresses in assembly, and any ROM data.
- `tools/common/provcheck.py` — provenance hygiene on tracked files, staged
  content, commit messages, and full history.

`provcheck.py` refuses a base64-obfuscated vocabulary. R0 decoded it to
determine what the corpus forbids; the decoded list covers AI tool and vendor
names, "large language models", "sub-agents"/"agents", "co-authored-by",
"generated with", "claude.md", wiki-style note links, em/en dashes, and certain
reserved path names.

**Implication.** This is a constraint on the *upstream* repository's own
commit hygiene and tells us nothing about Gorgon Ritcher's conventions. It is
recorded because it is evidence about how the upstream author regards the
provenance of the material, and because R0 must not mistake it for a rule binding
this project. Gorgon Ritcher has no such hook installed and no equivalent policy;
if the owner wants one, that is a separate decision.

**No obligation transfers.** Gorgon Ritcher commits are not subject to these
checkers.

---

## 5. Research accessibility without external material

### GR-R0-009 — What R0 can and cannot support

**Classification:** `INFERRED` · **Confidence:** high

| Research need | Supportable now? | Basis |
|---|---|---|
| Read original code structure and algorithms | **Yes** | `asm/ct` (179,733 lines) + `src/ct` (127,759 lines) |
| Recover behavioural semantics per subsystem | **Yes** | 3,987 documented routine headers + `config/ct/ram/*.csv` |
| Learn content formats and data layout | **Yes** | Converter source (72 part modules) + `config/ct/rom/common.csv` |
| Study native-port architecture | **Partly** | `native/ct` source readable; engine API only via call sites |
| Confirm byte-exactness | **No** | Needs ROMs (`GR-R0-005`) |
| Confirm C↔asm equivalence | **No** | Needs ROMs (`GR-R0-005`) |
| Extract actual game content | **No** | Needs ROMs (`GR-R0-005`) |
| Run or observe the remaster | **No** | Needs nativeshvc (`GR-R0-006`) |
| Verify cinematic / restored-script paths | **No** | Needs PS1 disc / DS cartridge |

The corpus is therefore **sufficient and accessible** for R1 and R2, which are
the phases that recover behaviour and architecture from code. It is
**insufficient for verification** until the owner supplies the ROMs.

### GR-R0-010 — Documentation inventory

**Classification:** `ESTABLISHED` · **Confidence:** high

`docs/ct/` holds the corpus's own methodology and design documentation:

| Document | Lines | Relevance |
|---|---:|---|
| `STANDARD.md` | 208 | The decompilation standard: what ASM/C must be exact about, certification method §6, "what is never committed" §7 |
| `WRITING.md` | 163 | How to read/write/name/file/check a routine |
| `SOUND_DRIVER.md` | 343 | SPC700 driver, its memory and commands |
| `native/PLAN.md` | 178 | Native design: layout, frame and waits §2, picture §3, data §4, closed standard §5, "what is not converted" §6 |
| `native/ORIGINAL_BUGS.md` | 201 | **195 documented bug rows** in table form |
| `native/MOVIES.md` | 234 | PS1 cinematic decoding |
| `native/WIDE_VIEW.md` | 172 | Widescreen extension |
| `native/TOUCH.md` | 192 | Touch controls |
| `native/SOUND.md` | 146 | Native sound |
| `native/RESTORED.md` | 141 | DS restored script |
| `native/PAUSE.md` | 84 | Quick save |
| `native/BUILD.md` | 68 | Build, nativeshvc dependency |
| `native/areas/*.md` | 2,577 | **38 per-area documents** (`field`, `battle`, `btlgfx`, `menu`, `world`, `scene`, `shell`, `text`, `sound`, each with `_a`–`_e`/`_lots` parts) |

`ORIGINAL_BUGS.md` is the single most important document for mandate §3.3. It is
a table of `Where (record) | What the original did | What happens now | File`,
with **195 rows**. Of these, **10 are explicitly retained** as "part of the
balance" — upstream deliberately kept bugs that affect gameplay balance, e.g.
the enemy target-list quirk (`battle/target_lists.c`), the fewest-HP targeting
search (`battle/target_choice_search.c`), and a Mad Bat condition
(`enemy_conditions_battle.c`). The remaining ~185 are fixes.

**Implication.** This document is a ready-made inventory of exactly the
category the mandate calls "upstream changes introduced by the native remaster,"
each already annotated with whether upstream kept or changed it. R2 and R6 should
use it as the seed list for the owner's disposition review, rather than
rediscovering divergences. It also demonstrates upstream's own discipline:
keeping a bug is a recorded decision, not an accident.

`docs/ct/native/areas/*.md` (38 files) document the native implementation area
by area, including explicit "No native form", "Merged", and "New" sections that
name original routines the port dropped, folded, or invented. `field.md`, for
instance, lists routines with no native counterpart as hardware-only or dead
code. These are high-value R1/R2 inputs.

---

## 6. Additional findings

### GR-R0-011 — A complete ROM conversion pipeline already exists upstream

**Classification:** `ESTABLISHED` · **Confidence:** high

This is the most consequential discovery for R3, and it was not anticipated in
the mandate's framing of R3 as work to be done from scratch.

`native/ct/tools/convert.py` builds `assets/game.dat` from the player's two
cartridges. Its architecture:

- Content categories are declared in `native/ct/src/data/parts.h` as
  `PART(name)` / `SOUND_PART(name)` — **36 parts**, and `convert.py` parses that
  very header to drive conversion. The parts are: `text`, `scene_core`, `sound`,
  `scene_title`, `pause`, `field_figures`, `shell`, `world_script`, `world_map`,
  `world_figures`, `world_dial`, `field_places`, `field_moving`,
  `scene_turning`, `scene_future`, `field_numbers`, `field_screen`,
  `field_scripts`, `btlgfx_actions`, `menu_screens`, `menu_pictures`,
  `menu_lists`, `items`, `battle_attacks`, `battle_enemies`, `battle_party`,
  `btlgfx_effects`, `btlgfx_figures`, `btlgfx_windows`, `btlgfx_scene`,
  `scene_whirl`, `scene_craft`, `scene_flight`, `scene_staff`, `scene_race`,
  `field_sides`.
- Each part is one Python module under `native/ct/tools/convert/` (72 part
  modules, plus `__init__.py`) exposing `build(rom, pack)`.
- ROM access is abstracted behind `convert/cartridge.py`: a `Cartridge` class
  with `u8/s8/u16/s16/u24/u32/bytes/unpack/unpack_size` and a `ver(us, jp)`
  version selector, so "the cartridge's places are written there and nowhere
  else".
- The custom LZ-style unpacker is fully implemented in `cartridge.py`
  (`unpack_size`), documented in its docstring as flag-byte groups of eight
  items with 12/11-bit back-offsets and 4/5-bit lengths.
- Output format is `convert/pack.py`: named sections of uniform elements
  (`raw`, `numbers`, `records`, `blocks`), 16-byte alignment, C-struct layout
  strings, little-endian, with `SHARED` / `SHARED_JAPANESE` sets marking content
  identical across versions so it is stored once. Language is an axis of the
  file format (`BOTH, ENGLISH, JAPANESE, RESTORED`).
- `convert/scene_program.py` handles the packed scene program at `C31313`,
  including three documented US/JP offset shifts (`MOVED`).

**Implication.** R3 has a working, readable reference for every content
category, including the exact cartridge offsets and record widths for items,
enemies, attacks, techs, shops, menus, world maps, and event scripts. This
substantially reduces R3's discovery cost. It also means the mandate's caution
applies with force: **do not prematurely select native content formats** —
upstream already selected one (`pack.py` sections), and R3 must evaluate it as a
proposal, not inherit it.

A second, parallel implementation exists at `native/ct/setup/convert/` (72 `.c`
files plus `base.c/h`, `convert.c/h`, `ds.c/h`, `python/`, `restored/`). These
are C-side consumers and converters of the same content, and R3 must determine
their relationship to the Python converters rather than assume either is
canonical.

### GR-R0-012 — Event scripts are preserved as bytecode, not translated

**Classification:** `SOURCE-DERIVED` · **Confidence:** high (of the documented
design); its correctness is `UNRESOLVED`

Directly relevant to mandate §3.5's question of whether original event bytecode
can be faithfully translated into Luau.

`native/ct/tools/convert/field_scripts.py` states the design explicitly:

> "A script stays as the cartridge has it, unpacked: a byte that says how many
> objects it is for, then for each object where its sixteen functions begin, then
> the commands. Every place in it is counted from behind that first byte, and a
> jump from its own byte, so nothing has to move."

Constants observed: `SCRIPTS = 513`, `FIRST_WORLD = 0x1F0`, `FUNCTIONS = 16`.
The converter carries a full `LENGTHS` table mapping every command opcode to its
byte length, plus `JUMP_AT` giving the operand offset that holds a conditional
jump's displacement. Only two operand kinds are rewritten: command `$B8` (text
list address → list number) and `$48`–`$4E` (work-RAM address → named
`EventMemory` field).

`docs/ct/native/areas/field.md` confirms: "A script stays a block of bytes and
its jumps stay offsets into it... The original's packed and long pointers are
gone."

**Implication.** Upstream chose to keep event scripts as **original bytecode with
relocated operands**, and to interpret them at runtime, rather than translate
them to a modern scripting representation. That is a real, documented decision by
an engineer who had full visibility of the event system — significant evidence
for R4, and a counterweight to any assumption that translation to Luau is
straightforward. The mandate's own caution ("do not assume that direct
translation is necessarily correct") is vindicated by upstream's choice, though
upstream's reasons are not stated and must not be invented.

The opcode-length table in `field_scripts.py` is itself a complete, machine-
readable specification of the event command set's encoding, which R2 can use to
enumerate the command space. The *semantics* of each command must still be
recovered from `src/ct/field/event_*.c`.

### GR-R0-013 — Original defects are documented and dispositioned, not hidden

**Classification:** `ESTABLISHED` · **Confidence:** high

Beyond `ORIGINAL_BUGS.md` (195 rows, `GR-R0-010`), the corpus distinguishes
defect classes in a way R2 must respect:

- `STANDARD.md` §3: "odd results and bugs that are defined" must be preserved in
  the C; a bug that would "wreck the machine" is documented in the routine header
  rather than reproduced.
- `config/ct/stack_bugs.csv` and `config/ct/odd_ops.csv` record unusual
  instruction behaviour per routine.
- `src/ct/field/battle_handover.c` shows the pattern in practice: routine headers
  carry `WHAT IT DOES / HOW / Entry / Exit / WAITS`, with bugs noted in prose.

**Implication.** The corpus already separates *intended behaviour*, *observable
behaviour*, and *defect* at the per-routine level. R2 should adopt the same
three-way split per mandate §3.3 rather than flattening it.

---

## 7. Project workspace state

### GR-R0-014 — Gorgon Ritcher workspace

**Classification:** `ESTABLISHED` · **Confidence:** high

`~/Documents/GitHub/Gorgon-Ritcher`, remote
`https://github.com/DaCodeChick/Gorgon-Ritcher.git`, branch `main`, clean tree,
in sync with `origin/main`.

The workspace advanced **during** the R0 investigation, from `c7cdb3b`
("Initial commit") to `477931c6987d155d6198d0f6c7ee947ee490acce` ("Add clang-
format config and ignore .DS_Store", DaCodeChick, 2026-12-29 14:03:32 -0800).
R0 did not create either change; both appeared between the first and last status
check. This is recorded so the pin above is unambiguous.

At `477931c` the repository contains exactly three tracked files: `.clang-format`,
`.gitignore`, `LICENSE` (AGPL-3.0, 661 lines). There is **no** `README.md`, no
`AGENTS.md`, no source, no build system, and no `docs/` before this phase.

**Project conventions established so far** (from `.clang-format`, the only
conventions document present):

- LLVM base style, 2-space indent, 120-column limit, Allman braces.
- `RemoveBracesLLVM: true` — single-statement bodies carry no braces, requiring
  clang-format ≥ 17 (host has 23.1.8).
- Pointer alignment left. Includes sorted and regrouped.
- Include categories name `<SDL3/...>` (priority 4), `<luau.h>`/`<lauxlib.h>`
  (priority 5), GLM (6), and **`<entt/...>` (7)** — consistent with the
  authorised SDL3 + Luau stack, and implying Entity/Component for entities.
  It also carries categories for `<sc/...>` (2) and `<psx/...>` (3), which match
  no authorised dependency and appear to be inherited from another project.
- A comment references `docs/guidelines/cpp.md §6`, a path that **does not exist**
  in this repository.

**Implication — superseded by OD-R0-01.** R0 inferred that the `<entt/>` category
signalled ECS intent for this project. **That inference is withdrawn:** the owner
confirmed the file was carried over from Severed Chains, and these categories are
residual artifacts, not intent. The file was corrected in commit `04d1f79`;
EnTT, ECS, PSX and Severed Chains conventions are not authorised requirements.
See §8, OD-R0-01.

**Host toolchain** (verified present): Python 3.15.3, Apple clang 21.0.0,
clang-format 23.1.8, CMake 4.5.2, git 2.54.0.

---

## 8. Owner dispositions (OD-R0-01 … OD-R0-05)

Received from the project owner on 2026-12-29, in response to the R0
CONDITIONAL PASS. These are binding for this project and close R0.

### OD-R0-01 — Inherited formatting configuration

**Closes Q4.** The `.clang-format` configuration was **inadvertently carried over
from Severed Chains**.

Its references to EnTT, ECS, PSX, Severed Chains namespaces, and the nonexistent
project guidelines are **residual configuration artifacts, not evidence of
architectural intent**. EnTT, ECS architecture, PSX compatibility, and
Severed Chains-specific conventions are **not authorised requirements** for
Gorgon Ritcher.

**Finding `GR-R0-014` is therefore retracted in part.** Its inference that the
`<entt/>` include category implied ECS intent for this project is **withdrawn**;
the category was inherited noise. The observation that the file was inherited is
confirmed — R0 independently established it is byte-identical to
`code-etc/cpp/.clang-format`, another DaCodeChick repository, which corroborates
the owner's account.

**Action taken (commit `04d1f79`).** Removed the `<entt/>`, `<psx/>` and `<sc/>`
include categories, the `<GLM/|glm/>` category, and the dangling
`docs/guidelines/cpp.md §6` comment reference. Renumbered the remaining priorities.
All general C++ conventions preserved unchanged (LLVM base, 2-space indent, 120
columns, Allman braces, left pointer alignment, `RemoveBracesLLVM`). No new
architectural dependency introduced.

**Judgement recorded for owner visibility.** GLM was removed although the owner
did not name it explicitly: GLM is a third-party library outside the authorised
C++23/SDL3/Luau stack, and mandate §2 forbids introducing libraries without
established necessity. Removing an include-ordering category does not prevent a
future authorisation of GLM. If the owner intends GLM, it should be added back
when the necessity is established, not retained as a leftover. Raised as **Q10**.

**Verification.** `clang-format` 23.1.8 parses the config and applies it
regrouping includes by category and reducing single-statement braces as
intended. `docs/guidelines/cpp.md` was **not** created — with its referencing
comment removed there is nothing for it to serve, and creating project
convention documents was not authorised.

### OD-R0-02 — Missing ROMs

**Closes Q1; `GR-R0-005` remains a standing blocker, not a defect.**

The absence of original ROM images is acknowledged. It is a **blocker for
ROM-dependent execution, conversion, and verification activities, but not for
static research**.

Directives:

- Continue source-based research.
- **Record any finding that requires subsequent ROM-backed verification as
  pending verification.**
- **Do not obtain ROM images independently.**

**Effect on R0.** The conditional pass is accepted on this basis: R0's research
value stands without the ROMs, and the verification gap is a standing condition
rather than a defect to be resolved within R0.

**Pending-verification register.** Findings requiring ROM-backed confirmation are
marked `PENDING VERIFICATION` in phase documents. As of R0 closure, `GR-R0-004`
(byte-exactness, C↔asm equivalence, untested instruction counts) and `GR-R0-011`
(actual extracted content, record widths, compression behaviour) are pending.
Per the owner's instruction these are carried forward, not blocking.

### OD-R0-03 — Missing nativeshvc dependency

**Closes Q2; `GR-R0-006` remains a standing boundary, not a defect.**

The absence of nativeshvc is acknowledged. Its architecture is **relevant as
comparative research material**, but it is **not an authorised Gorgon Ritcher
runtime dependency**.

Directives:

- Distinguish between research requiring inspection of nativeshvc and research
  that can proceed using the existing corpus.
- **Do not introduce nativeshvc into the Gorgon Ritcher build or runtime.**

**Effect on the research plan.** R1 proceeds against the corpus alone. Where the
owner's R1 brief asks about "the extent to which upstream native execution
remains coupled to SNES abstractions", R1 answers it **from `native/ct` source
and its call sites into the `nshvc` API**, and records the limits of that method.
A dedicated nativeshvc inspection is not scheduled and is not required.

#### Amendment — OD-R0-03A (recorded at R2; original decision preserved above)

**nativeshvc is now available locally and is registered as a supplemental corpus.**
See [R0S-nativeshvc-registration.md](R0S-nativeshvc-registration.md).

| | |
|---|---|
| Corpus identifier | `NSHVC@9f26b1e` |
| Commit | `9f26b1e3eb14b49d5834fc88f583774237ef1b3d`, branch `main`, tree clean |
| Licence | AGPL-3.0, explicitly claimed (`NOTICE`) — no ambiguity of the kind in `GR-R0-007` |
| API version | 6.41.4 |
| Compatibility | **Compatible.** All 75 `nshvc_*` symbols `native/ct` calls resolve; the port has no version pin; its "Cathode Ray" usage places it at ≥ 6.37, same major version |

**What the amendment changes:** the *research-access* half of `GR-R0-006`. The
blocker is resolved for static inspection.

**What it does not change.** OD-R0-03's operative directive stands verbatim: **do
not introduce nativeshvc into the Gorgon Ritcher build or runtime.** It is not an
authorised dependency, not a runtime dependency, and not an architectural
foundation. This is recorded as an addition, not a revision: the sentence above
remains in force.

Three further limits on the amendment:

1. **Not executed and not built**, by owner instruction. Neither repository was run.
2. **No authority on original game behaviour.** nativeshvc is the engine upstream's
   port targets. It answers "what does the engine do", never "what does Chrono
   Trigger do". Evidence-hierarchy position: alongside the upstream port (tier 4),
   below the reconstruction.
3. **No code is copied.** AGPL-3.0 with a network source obligation makes the
   conservative rule from OD-R0-04 apply more firmly, not less. Licence
   *compatibility* with Gorgon Ritcher's AGPL-3.0 is not authorisation to depend.

**Effect on the verification register.** The register's blanket prohibition on S4 is
replaced by **per-activity assessment**, per the owner's R2 supplement. An
independently executed test requiring neither ROM images nor the native port may
qualify as S4 with documented methodology, scope and limitations. **No activity has
been reclassified yet** — eligibility is not verification, and the availability of
nativeshvc verifies no behavioural claim.

This sharpens `GR-R0-006`: nativeshvc is a **comparison subject**, never a
dependency. Upstream's engine is prior art for this project's architecture
question, studied for what it retained from the hardware model, not adopted.

### OD-R0-04 — Licensing and provenance

**Closes Q3 at the operational level; the legal question stays open by design.**

The unresolved licensing disposition is **accepted as such** — the owner is not
resolving it, and R0's finding stands.

Directives:

- Continue to distinguish **independently authored upstream tooling** from
  **reconstructed original game code** and **copyrighted game content**.
- **Do not interpret the root CC0 license as definitive authorisation to
  redistribute reconstructed game code.**

**Effect.** `GR-R0-007` is confirmed and operative. Every reuse decision in R3
and R4 must state which of the three categories a component falls in. The
conservative default holds: reconstructed game code (`asm/ct/`, `src/ct/`,
`native/ct/src/`) is studied, never copied; CC0 tooling (`tools/ct/`,
`tools/common/`) is the clearly reusable portion; original game data and content
never enters this repository.

### OD-R0-05 — Existing ROM conversion pipeline

**Closes the format question raised by `GR-R0-011`, and constrains Q5.**

The upstream ROM conversion pipeline is recognised as a **significant research
resource**. Its extraction algorithms, cartridge offsets, record layouts,
compression handling, and content relationships shall receive **comprehensive
examination during R3**.

Three constraints, stated precisely:

1. **The upstream `game.dat` format is not automatically adopted** as Gorgon
   Ritcher's native content format.
2. **Upstream preservation of original event bytecode is evidence of an existing
   implementation strategy, not a binding architectural decision.**
3. Investigate the implications of bytecode preservation **without presuming
   either bytecode preservation or Luau translation to be the correct
   solution**.

**Effect.** This is a correct and important correction to R0's framing. R0
recorded upstream's bytecode choice as "significant evidence" for R4; that is
sound as evidence about *upstream's* decision, but must not be allowed to anchor
this project's design. R0's `GR-R0-012` implication is therefore **narrowed**:
it establishes that a bytecode-preserving strategy is viable and was chosen under
full information, and nothing more. It does **not** establish that bytecode
preservation is correct, that Luau translation is wrong, or that the two are the
only options.

R4 must therefore evaluate event-script representation as an **open design
space**, including options R0 did not consider — for example a compiled
hardware-independent intermediate representation distinct from both raw bytecode
and Luau source, or a hybrid where scripts are data interpreted by a native
host. No option is prejudged.

### Outstanding blocker register (after owner disposition)

| ID | Blocker | Status after OD | Blocks |
|---|---|---|---|
| `GR-R0-005` | Reference ROMs absent | **Accepted, standing.** Do not obtain independently. Findings marked pending verification. | ROM-dependent execution, conversion, verification only. Static research unblocked. |
| `GR-R0-006` | nativeshvc absent | **Accepted, standing.** Comparative subject, never a dependency. *(Amended by `OD-R0-03A` — nativeshvc is now available and registered at `NSHVC@9f26b1e`; the directive stands verbatim. See [registration](R0S-nativeshvc-registration.md). This R0 record is preserved as written.)* | Nothing in R1. Native API knowable from call sites. |
| `GR-R0-007` | Licensing boundary | **Accepted as unresolved by design.** Conservative reuse default applies. | Not blocking. Constrains R3/R4 reuse decisions. |
| `GR-R0-014` | Formatting remnants | **Closed** by OD-R0-01, commit `04d1f79`. | Nothing. |

### Research questions carried forward

| ID | Question | Phase | Disposition |
|---|---|---|---|
| Q5 | Why did upstream preserve event scripts as bytecode rather than translate them? | R2, R4 | Open. Per OD-R0-05, upstream's reasoning is not documented and must not be invented; the choice is not binding. |
| Q6 | Does the C reconstruction's documented read-ordering weakness affect RNG, timing, or interrupt-sensitive subsystems? | R1, R2 | Open, promoted into R1 scope. |
| Q7 | Disposition of each of the ~185 fixed and 10 retained original bugs? | R6 | Open. |
| Q8 | Which of the 36 `parts.h` categories map cleanly onto hardware-independent content? | R3 | Open; examination authorised by OD-R0-05. |
| Q9 | How much of `config/ct/ram/*.csv` is genuine game state versus hardware scratch? | R1, R2 | Open, promoted into R1 scope. |
| **Q10** | Does removing `<GLM/|glm/>` (OD-R0-01) match owner intent, or is GLM authorised? | R4 | **New, raised by R0.** Minor; no action unless GLM is intended. |

---

## 9. Completion criteria and disposition

R0's completion criteria, and their status:

| Criterion | Status | Evidence |
|---|---|---|
| Corpus revision established | **Met** | `GR-R0-001` — commit, tree, tag, author, parent |
| Provenance recorded | **Met** | `GR-R0-001`, `GR-R0-007` |
| Working-tree status recorded | **Met** | `GR-R0-001` — clean, verified before and after |
| Corpus sufficiently complete and accessible | **Met, conditionally** | `GR-R0-009` — sufficient for R1/R2, insufficient for verification |
| Source directories, docs, tools, configs, tests inventoried | **Met** | `GR-R0-002`, `GR-R0-003`, `GR-R0-010` |
| Missing or externally required material identified | **Met** | `GR-R0-005`, `GR-R0-006` |
| Reproducible references to source evidence | **Met** | `CT@6d93df1:<path>` notation, `docs/research/README.md` |
| Licensing and copyright boundaries established | **Met, with unresolved legal question** | `GR-R0-007`, `GR-R0-008`, Q3 |
| Reference corpus unmodified | **Met** | `GR-R0-001` preservation evidence |
| Research documentation created in project workspace | **Met** | `docs/research/` at `477931c`+ |
| Blockers requiring owner intervention identified | **Met** | §8, Q1–Q4 |

### Disposition: **CONDITIONAL PASS — accepted by owner, R0 closed**

*Owner disposition received 2026-12-29 (OD-R0-01 … OD-R0-05). The conditions
below are accepted as standing characteristics of the research environment, not
defects to be resolved within R0. R1 is authorised to proceed on the corpus
alone.*

**Pass.** The corpus is present, complete, unmodified, internally consistent
(where R0 could check), well documented, and sufficient to support R1 and R2
research from source. Its self-reported routine counts reconcile exactly against
its own source (`GR-R0-004`). Research accessibility is established.

**Conditional on:**

1. **`GR-R0-005`** — Reference ROMs absent. No equivalence claim, byte-exactness
   claim, or content extraction can be independently verified. R3 pipeline work
   and any R2 conclusion resting on execution are blocked.
2. **`GR-R0-006`** — nativeshvc absent. The native remaster cannot be built or
   run; its engine API is knowable only from call sites.
   *(Amended by `OD-R0-03A`: nativeshvc is now available for research access only,
   registered at `NSHVC@9f26b1e`. It still may not be built or run. Recorded here as
   an annotation; the R0 text above is preserved unchanged.)*
3. **`GR-R0-007`** — Licensing boundary unresolved at the legal level. The
   corpus's CC0 designation must not be read as covering reconstructed game
   code, and this project must not rely on that reading until the owner decides.

**Not a defect of the corpus.** Items 1 and 2 are external dependencies the
corpus deliberately excludes (`STANDARD.md` §7, "What is never committed"); item
3 is a genuine ambiguity in how upstream expressed its licensing intent.

**Owner disposition.** Proceed to R1 (reference architecture audit), which needs
no external material — confirmed by OD-R0-02 and OD-R0-03. R3 verification work
remains gated on ROM supply, and ROM images must not be obtained independently.

---

## Appendix A — Reproducing R0

All commands are read-only. Run from `~/Documents/GitHub/chronotrigger` unless
noted. `GIT_OPTIONAL_LOCKS=0` prevents git from refreshing the index.

```sh
export GIT_OPTIONAL_LOCKS=0

# Corpus identity
git rev-parse HEAD HEAD^{tree}
git log -1 --format='%H%n%an <%ae>%n%ad%n%s'
git status --porcelain=v1 -b
git for-each-ref --format='%(refname:short) %(objectname) %(creatordate:short)' refs/tags
git rev-list --left-right --count HEAD...origin/main

# Inventory
git ls-files | wc -l
for d in asm src config docs native release tools; do echo "$d $(git ls-files $d | wc -l)"; done
git ls-files | sed 's/.*\.//' | sort | uniq -c | sort -rn

# Routine-count reconciliation (GR-R0-004)
grep -rh '^ \* @routine' src/ct --include=*.c | wc -l            # 3987
grep -rh '^ \* @routine' src/ct/sound/driver/*.c | wc -l         # 152
grep -rh '@routine_jp' src/ct --include=*.c | wc -l              # 10

# Absent external dependencies
ls references/ 2>&1          # missing
ls ~/Documents/GitHub/nativeshvc 2>&1   # missing
```

`provcheck.py`'s decoded vocabulary (`GR-R0-008`) is obtained by base64-decoding
the `WORDS` literal in `tools/common/provcheck.py`.

## Appendix B — Files inspected

R0 read in full: `README.md`, `LICENSE`, `setup.sh`, `.gitignore`,
`docs/ct/STANDARD.md`, `tools/ct/rom.py`, `native/ct/tools/convert/cartridge.py`,
`.clang-format` (project workspace), `LICENSE` (project workspace).

R0 read in part (head, or targeted sections): `docs/ct/native/PLAN.md`,
`docs/ct/native/ORIGINAL_BUGS.md`, `docs/ct/WRITING.md`,
`docs/ct/native/areas/field.md`, `docs/ct/native/BUILD.md`,
`docs/ct/native/MOVIES.md`, `native/ct/tools/convert.py`,
`native/ct/tools/convert/pack.py`, `native/ct/tools/convert/field_scripts.py`,
`native/ct/tools/convert/scene_program.py`, `native/ct/src/data/parts.h`,
`native/ct/CMakeLists.txt`, `native/ct/src/movie/movie_net_weights.h`,
`native/ct/compute/network.c`, `tools/common/provcheck.py`,
`.githooks/pre-commit`, `.githooks/commit-msg`,
`src/ct/field/battle_handover.c`, `config/ct/parts.csv`,
`config/ct/ram/{common,field}.csv`, `config/ct/rom/common.csv`,
`native/ct/localization/manifest.json` (first entries).

R0 counted or enumerated without reading contents: all remaining files, via
`git ls-files`, `wc -l`, and `grep -c`.