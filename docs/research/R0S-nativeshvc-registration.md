# R0-S — Supplemental Corpus Registration: nativeshvc

| Field | Value |
|---|---|
| Corpus | **nativeshvc** |
| Corpus identifier | **`NSHVC@9f26b1e`** |
| Commit | `9f26b1e3eb14b49d5834fc88f583774237ef1b3d` |
| Branch | `main` |
| Tag at HEAD | none (only tag in repo: `exact-console-3.0`, elsewhere) |
| Working tree | **clean** — 0 changes |
| Commits | 351 |
| Author (HEAD) | Jeffrey Wilbur — *same author as the primary corpus* |
| Head commit date | 2026-12-29 |
| Remote | `https://github.com/jeff-strutb/nativeshvc.git` |
| Registered under | OD-R0-03 amendment |
| Access | **Research only. Read-only.** |

Citation notation for this corpus: `NSHVC@9f26b1e:<path>:<lines>`.
Primary corpus notation remains `CT@6d93df1:<path>:<lines>`.

## 1. Authority and limits of this registration

Per the OD-R0-03 amendment:

- **Research access only.** nativeshvc is **not** a Gorgon Ritcher build dependency,
  runtime dependency, or architectural foundation.
- **Not executed, not built.** Neither reference repository was run. All findings
  below are from static inspection.
- **Not an authority on original game behaviour.** nativeshvc is the *engine*
  upstream wrote its port against. It tells us what upstream's native execution
  model is, never what Chrono Trigger does. Evidence hierarchy position: below the
  original ROM and the reconstruction, alongside the upstream port (tier 4).

**OD-R0-03 is preserved, not replaced.** The original decision ("do not introduce
nativeshvc into the Gorgon Ritcher build or runtime") stands in full. This
registration resolves only the *research-access* half of the blocker recorded as
`GR-R0-006`.

## 2. Proportionality

The owner directed a proportionate R0-style inventory, not an exhaustive audit, and
directed against a standalone audit unless necessity is established. This document
establishes identity, provenance, compatibility and structure. **It does not audit
nativeshvc's implementation.** That would be out of proportion; nativeshvc is
consulted on demand by the R2 packages that need it.

## 3. What the repository is

`NSHVC@9f26b1e:README.md:1-9` — *"nativeshvc is a native engine for decompiled SNES
games. It gives a game everything the SNES gave it, natively, with zero emulation.
It's to decompiled SNES games what Unity is to its games."*

**Engine API version 6.41.4** — `NSHVC@9f26b1e:include/nshvc/nshvc.h:18-20`:

The public header defines three version macros — major, minor, and patch — at
`include/nshvc/nshvc.h:18-20`, resolving to **6.41.4**. They are named for the engine and
are the authoritative version source for the registered revision.

Stated independently at `NSHVC@9f26b1e:docs/api.md:1135` — *"This version is
6.41.4."*

### Structure

271 tracked files:

| Area | Files | Content |
|---|---:|---|
| `src/` | 127 | `engine/` 64, `render/` 35, `host/` 24, `dsp/` 4 |
| `examples/` | 81 | engine usage examples |
| `tests/` | 42 | engine tests |
| `tools/` | 7 | build/tooling helpers |
| `docs/` | 7 | see §5 |
| `include/` | 1 | `nshvc/nshvc.h` — 659 lines, the whole public API |
| root | 6 | `CMakeLists.txt`, `LICENSE`, `NOTICE`, `README.md`, `.gitignore`, `cmake/` |

**The public API is one 659-line header.** That is small enough to reason about
comprehensively, which is why the compatibility check in §4 is tractable.

### Head commit

*"Keep Cathode steady at 120 Hz, and work each picture out once (6.41.4)"* — a
patch-level engine fix to the CRT filter. Nothing here bears on game semantics.

## 4. Compatibility with the revision the CT port expects

**This was the registration's principal risk.** The owner directed: *"Do not assume
that the available nativeshvc revision matches the revision expected by the Chrono
Trigger native port."*

### What the port expects

`CT@6d93df1:native/ct/CMakeLists.txt:4`:

The file declares a cache variable naming the engine's root, defaulting to a path three
directory levels up from `native/ct/` and into a sibling directory called `nativeshvc`
(the build line is at `:4`; it is described rather than reproduced, per OD-R0-04).

Relative to `native/ct/`, `../../../nativeshvc` resolves to a **sibling directory of
the chronotrigger repository** — exactly where nativeshvc now is. The path contract
is satisfied.

`CT@6d93df1:docs/ct/native/PLAN.md:4` states the contract is
`../nativeshvc/docs/api.md`, and `PLAN.md:173` gives a syntax-check command using
`-I../nativeshvc/include`.

**No version pin exists.** No `NSHVC_API`, `NSHVC_VERSION` or version assertion
appears anywhere in `native/ct`. The port constrains nothing about the engine's
version.

### Evidence of compatibility — three independent checks

**Check 1 — every symbol the port calls exists.** `native/ct/src` calls **75
distinct `nshvc_*` entry points**. Against nativeshvc `9f26b1e`:

| Source of truth | Symbols | CT calls unresolved |
|---|---:|---:|
| `include/nshvc/nshvc.h` | 152 | **0** |
| `docs/api.md` | 204 | **0** |
| Either | 205 | **0** |

**All 75 resolve.** No symbol the port depends on is absent.

**Check 2 — the stability rules make drift non-breaking.**
`NSHVC@9f26b1e:docs/api.md:1133-1141`:

> - **Major (7.0):** the only release that may change or remove anything a game uses.
> - **Minor (6.1):** may only add calls, settings, or fields at the end of a struct
>   that a zeroed struct leaves off. A 6.0 game builds and plays the same.
> - **Patch (6.0.1):** fixes where the engine differs from what this document describes.

The available revision is **6.41.4 — the same major version**. Under these rules a
minor or patch release **cannot** have removed or changed anything the port uses.
This is a documented contract, not an inference from symbol names.

**Check 3 — the port already targets a late 6.x.** `native/ct` uses the term
**"Cathode Ray"** in its own settings UI
(`CT@6d93df1:native/ct/src/pause/pause_panel.c:86`,
`native/ct/src/system/settings.h:20-21`, `settings.c:16`). Per
`NSHVC@9f26b1e:docs/api.md:1195`, `nshvc_display_filter` arrived at **6.37**, and
per `NSHVC@9f26b1e:docs/api.md:1148` — *"Before 6.41, Cathode was called the display
filter"* — the filter itself arrived at **6.37** (`api.md:1195`). The port's use of
the post-rename name places it at **≥ 6.37**, within the same major version as the
available 6.41.4.

`native/ct/src/system/settings.c:16` also shows the port handling engines that
predate the feature: *"0 in the files from before there was one: they had no use for
this byte."* The port is written to tolerate version variation.

### Verdict — corrected after owner review

**My first statement of this was an overclaim and is withdrawn.** I wrote:
*"Compatible, on documented contract plus three independent checks"*, and that a
minor or patch release *"cannot have removed or changed anything the port uses."*

**What the checks actually establish, individually:**

| Check | Establishes | Does **not** establish |
|---|---|---|
| 1 — 75 symbols resolve | The *names* the port calls exist in 6.41.4 | That they behave the same; that signatures are unchanged; that no new precondition appeared |
| 2 — stability rules | That the engine author *promises* minor releases add rather than remove | That the promise is true; it is a **documented policy, not a demonstrated property**. It also speaks to the **API surface only** | \ \n| 3 — "Cathode Ray" usage | That the port was written at ≥ 6.37 | Anything about engine behaviour |

**The correction that matters.** Check 2 is the one I leaned on hardest, and it is
weaker than I presented. Three distinct weaknesses:

1. **It is a claim, not an observation.** `api.md`'s stability rules are the engine
   author's assurance. Treating a documented policy as *independent* evidence was
   wrong — it is the same source making a promise about itself.
2. **It covers the API surface, not the implementation.** "May only add calls,
   settings, or fields" constrains the header. It says nothing about whether a
   renderer, DSP, or scheduler changed underneath. **Implementation drift is not
   addressed by the policy at all.**
3. **It cannot be verified here.** Confirming it would require building and running
   the port across revisions — forbidden by the owner.

**Corrected classification:**

- **S1** — the 75 symbols resolve; the version is 6.41.4; the port targets ≥ 6.37.
- **S6 — unresolved** — whether nativeshvc `9f26b1e` is behaviourally compatible
  with the revision `native/ct` was developed against. **Retained as open**, per the
  owner's direction.

The API-level evidence is real and sufficient for the purpose this registration
serves — *consulting nativeshvc for comparative understanding*. It is **not**
evidence that the port would build or behave identically today. Since nativeshvc is
never built or linked (OD-R0-03A), that distinction does not currently block
anything, but it must not be glossed.

**This is recorded as a correction to this document, not a silent rewrite**: the
three checks remain documented above with their scope stated.

**Practical consequence:** nativeshvc is usable as *comparative evidence about
upstream's port*, which is what §3 of the authorization asks for. It is **not**
usable to settle questions about the original game, and — per the correction above —
**not** evidence that the port builds or runs unchanged against `9f26b1e`.

---

## 4A. Reconciliation of the symbol count (owner review)

The owner asked me to reconcile **75** symbols reported here against the **77**
reported in `GR-R1-001`, and to state whether the difference is methodology, scope,
or error.

**It is scope. Both figures are correct for their stated scope.**

| Scope | Distinct `nshvc_*` symbols | |
|---|---:|---|
| `native/ct` (all) — R1's stated scope | **77** | R1 wrote *"`native/ct` contains 138,446 lines of C that call into the engine through 77 distinct `nshvc_*` entry points"* |
| `native/ct/src` — the scope I used | **75** | R0S check 1 |

**The two symbols outside `src`** (S1, verified by set difference):

| Symbol | Found in | Nature |
|---|---|---|
| `nshvc_job_fn` | `native/ct/tools/movies/player.c:43`, `native/ct/tests/movie_playback.c:28` | A **type** used in a function signature, not a call |
| `nshvc_pixel` | `native/ct/shaders/movie.shade:154` | A **shader** call — and that file is not C at all |

**Neither is an entry point the game calls.** `nshvc_pixel` is inside a GPU shader
program; `nshvc_job_fn` is a typedef in tooling and test code. R1's phrase "entry
points" overstates both: 75 is the honest count of *game* entry points, 77 is the
honest count of *distinct symbols mentioned anywhere under `native/ct`*.

**Both counts were scoped correctly at the time and neither is an error.** The
discrepancy is that R1 described its scope as `native/ct` while its wording ("entry
points") implied calls, and R0S counted only `src` while calling the result "the
entry points the port calls". The precise statement is:

> **75 distinct `nshvc_*` symbols are called by the game's C sources; 2 further
> symbols appear in shaders and tooling; 77 distinct symbols appear anywhere under
> `native/ct`.**

### A second, smaller discrepancy found while checking

R1 gave the port's size as **138,446 lines of C**. The actual figure for `.c` + `.h`
under `native/ct` is **138,710** — a delta of **264**.

- **S1:** `native/ct` has 138,710 lines of C and H (tracked files; `find` and
  `git ls-files` agree exactly, and the tree is clean).
- **Inferred, not established:** exactly one file in the tree has 264 lines —
  `native/ct/src/input/touch_draw.c`. That would make R1's count the tree minus
  that file. The arithmetic is exact and the file is unique, but I found it by
  searching for the delta rather than by reproducing R1's method, so **this is a
  hypothesis, not a finding.**
- **Consequence: none.** R1's line count supported no conclusion; `GR-R1-001`'s
  argument rests on the call sites and `PLAN.md` §5, not on the line total. Recorded
  for accuracy because the register is supposed to be revisable in both directions.

**Neither discrepancy changes any compatibility conclusion.** §4's correction stands
independently of both.

## 5. Documentation

`NSHVC@9f26b1e:docs/`:

| File | Size | Relevance |
|---|---:|---|
| `api.md` | 131 KB | **The contract.** §11 holds the version history and stability rules. Primary consult. |
| `native-engine-plan.md` | 66 KB | Platform testing status — what upstream has and has not verified. |
| `snes-decomp-learnings.md` | 59 KB | **Directly relevant to R2.** Upstream's notes from decompiling. |
| `conversion-guide.md` | 9 KB | ROM/C → native conversion. Relevant to R3/R4. |
| `nativeshvc.md` | 4 KB | Overview. |
| `contract.md` | 607 B | Short. |
| `architecture.svg` | 8 KB | Diagram. |

**`snes-decomp-learnings.md` is the most valuable file here for R2**, and is not
about nativeshvc's implementation at all — it is upstream's account of what
decompiling taught them. It will be consulted where it bears on specific R2
questions rather than read wholesale.

## 6. Licensing and provenance

**AGPL-3.0**, full text at `NSHVC@9f26b1e:LICENSE` (661 lines).

`NSHVC@9f26b1e:NOTICE`:

> nativeshvc: a native Super Nintendo for decompiled games
> Copyright (C) 2026 Jeffrey Wilbur
> ... any distribution ... made available to users over a network, must keep this
> notice and the copyright line above, and must offer the complete corresponding
> source code under the same licence.

**Same author as the primary corpus**, same employer (`Strut B, LLC`, per
`README.md:8`).

**This is a materially different licensing position from the primary corpus.**
`GR-R0-007` recorded that the chronotrigger root LICENSE is CC0 while its README
disclaims ownership of the decompiled source — an ambiguity. nativeshvc has **no
such ambiguity**: AGPL-3.0, explicitly claimed, with network-use source obligation.

**Consequences for this project, recorded now so they are not discovered late:**

1. **Gorgon Ritcher is AGPL-3.0**, so an AGPL engine and an AGPL game are
   *compatible* in direction. That is a coincidence of the owner's stack choice, not
   a reason to link.
2. **nativeshvc remains excluded from the build and runtime** by OD-R0-03 and this
   amendment. Compatibility of licence does not imply authorization to depend.
3. **No code is copied.** Nothing in nativeshvc is a source for Gorgon Ritcher
   implementation. The same conservative rule as OD-R0-04 applies, and applies more
   firmly here because the licence is unambiguous.
4. **One embedded third-party component** is noted: controller databases in
   `src/host/common/pad_db_windows.h` and `pad_db_linux.h` come from
   SDL_GameControllerDB under the zlib licence (`NOTICE`). Recorded for completeness;
   not relevant to any R2 question.

## 7. Dependencies and external requirements

nativeshvc is a **platform-native engine**, not a portable library:

| Platform | Renderer | Linked |
|---|---|---|
| macOS (default) | Metal | Cocoa, QuartzCore, AudioToolbox, Metal, Foundation |
| Windows (default) | Direct3D 12, falling back to 11 | d3d11, dxgi, dxguid, winmm, ws2_32, iphlpapi, ole32, uuid, xinput9_1_0, hid, shell32, gdi32, user32 |
| Linux | Vulkan | dl, Threads |
| iOS | Metal | UIKit, CoreGraphics, QuartzCore |
| Android | GLES | nshvc_glue, android, log, aaudio, dl |
| Any | `none` | null host, no picture |

Renderer selectable via `NSHVC_RENDER` (`NSHVC@9f26b1e:CMakeLists.txt:9-31`).
Threads required (`CMakeLists.txt:67`).

**Relevance to R2:** none of this bears on game semantics. It is recorded because it
establishes that nativeshvc cannot be built or run in a headless research context
without choosing a renderer and host — a further reason not to attempt execution
without authorization, independent of the owner's instruction.

## 8. Relationship to the primary corpus

| | chronotrigger | nativeshvc |
|---|---|---|
| Identifier | `CT@6d93df1` | `NSHVC@9f26b1e` |
| Role | decompiled **game** | engine the port targets |
| Author | Jeffrey Wilbur | Jeffrey Wilbur |
| Licence | CC0 root, ambiguous for reconstructed source | AGPL-3.0, explicit |
| Contents | game code, asm, ROM config, tools | engine API, renderer, host, dsp |
| Authority on game behaviour | **high** (tiers 2–3) | **none** |
| In Gorgon Ritcher build | never | never |

**They are two halves of one project by the same author.** `native/ct` in the primary
corpus is a *game*; nativeshvc is the *engine* it calls. Neither is the other.

The path contract (`CT@6d93df1:native/ct/CMakeLists.txt:4`) confirms the intended
layout: chronotrigger and nativeshvc as **siblings**, with `native/ct` reaching up
three levels.

## 9. What this unblocks

`GR-R0-006` recorded nativeshvc's absence as a blocker. Reassessed per activity, not
by blanket rule, per the owner's §4:

| Activity | Before | Now | Basis |
|---|---|---|---|
| **VER-016** — whether upstream's 1628-byte work-RAM reduction is safe for native state sizing | Unreachable (OD-R0-03) | **Partly possible, statically** | `native/ct/src` is in the *primary* corpus and already readable; nativeshvc supplies the engine's state contract. Full answer needs execution. |
| Timing and scheduling questions | nativeshvc silent | **Consultable** | Run-ahead (`FRAMES_LATE_MOST`), frame pacing, `nshvc_ahead_*` are documented engine behaviour. |
| Rendering, sprites, palettes, scrolling, blending | nativeshvc silent | **Consultable** | `api.md` §3 documents the picture model natively. |
| Audio synthesis, sequencing, playback | nativeshvc silent | **Consultable** | `api.md` §6.4 (mix), `src/dsp/`. |
| Distinguishing original from upstream-native behaviour | partly | **Improved** | Engine constraints now visible, so upstream's port-specific choices are identifiable. |
| Converted-content consumption | nativeshvc silent | **Consultable** | `docs/conversion-guide.md`. |
| Comparative evidence for R4 | unavailable | **Available** | This is the amendment's main payoff. |

**What remains blocked regardless:**

- **Anything requiring ROM images.** VER-001…004, 012, 020, 023, 024, 027, 028, 029,
  032, 033 are unaffected by this registration. nativeshvc contains no game data.
- **Any executed verification.** The owner forbade building or running either
  repository. S4 therefore remains unreachable *for anything requiring a build*, but
  §10 below records the narrower path the owner opened.

## 10. Verification-register effect

The owner's §4 is explicit: *"Verification eligibility shall be assessed per
activity rather than through a blanket prohibition."* and *"An independently executed
test that requires neither ROM images nor the native port may qualify as S4 if its
methodology, scope, and limitations are documented."*

**This does not change the register yet.** No activity has been reclassified. The
register's standing rule — no S4 while OD-R0-02 and OD-R0-03 stand — is **amended in
principle but not yet in application**, because:

- VER-036 (whether a bare `BattleDivide` sees a stale `battle_product_high`) is
  statically checkable and remains **S2** until actually done. It does not become S4
  by merely being eligible.
- Activities needing a build remain blocked.
- Activities needing ROMs are untouched.

**"The availability of nativeshvc does not itself verify any behavioral claim"** —
honoured. Nothing above promotes a claim.

The one durable change: **the register's blanket S4 prohibition is replaced by
per-activity assessment**, and a documented methodology may qualify an
ROM-free, port-free test for S4. Recorded in the register itself.

## 11. Reconciliation of existing findings

Per the owner's §5 — revisit only where nativeshvc gives materially new evidence,
and record traceably rather than rewriting.

**`GR-R1-014` / `GR-R1-015` (native remaster comparative material).** These were
derived entirely from `CT@6d93df1:docs/ct/native/PLAN.md` and `native/ct`. R1 noted
the port's own closed rules (the 14 rules in PLAN.md §5) and its explicit decisions
(Flow wait mechanism, single contiguous state block, run-ahead). **No correction
needed** — those findings were about the port's documented intentions, and
nativeshvc's existence does not change what the port says about itself.

**What is newly available and was not claimed in R1:** R1 could not distinguish
whether a port behaviour was *upstream's choice* or *an engine constraint*. That
distinction is now investigable. This is an addition, not a correction.

**`GR-R1-016` (verification limits).** R1 recorded that upstream's equivalence
checking has 10 documented limits and that SPC timing is not claimed. nativeshvc's
`docs/native-engine-plan.md` (66 KB, "what I have and haven't tested on each
platform") may bear on this. **Not yet examined** — flagged for consultation rather
than asserted.

**No historical finding is rewritten.** No package is restarted.

## 12. Standing conditions carried forward

1. **Read-only.** No file modified, no branch changed, no state altered. Verified:
   0 working-tree changes at registration.
2. **Not executed, not built.** Per the owner's §4.
3. **Not a dependency.** OD-R0-03 and its amendment: research access only.
4. **No code copied.** AGPL-3.0 with network source obligation; the conservative
   rule from OD-R0-04 applies more firmly, not less.
5. **No authority on original behaviour.** nativeshvc answers "what does the engine
   do", never "what does Chrono Trigger do".
6. **`GIT_OPTIONAL_LOCKS=0`** used for all corpus inspection, as with the primary
   corpus.

## 13. Active pin reconciliation — `NSHVC@4bd88999` (6.43.1)

Recorded during R4 under the standing corpus-maintenance authorization. This
section **does not rewrite** the registration above: `NSHVC@9f26b1e` remains the
historical citation pin for every finding that names it, and every limit stated in
§1 and §4 still applies.

| Field | Previous | Active |
|---|---|---|
| Commit | `9f26b1e3eb14b49d5834fc88f583774237ef1b3d` | `4bd88999197840fb145c3bacb028a2e7639bbf5d` |
| API version | 6.41.4 | **6.43.1** |
| Tracked files | 271 | 277 |
| Access | research only, read-only | unchanged |

Six commits change Python-free engine/rendering/host code, shader sources, test
scenes and docs; `include/nshvc/nshvc.h` changes only its version macros and one
comment (6.42 shader function `nshvc_image_between`). No C API declaration is
added, changed or removed; `LICENSE` and `NOTICE` are unchanged. All 75 distinct
`nshvc_*` symbols named by `CT@21d4d3d:native/ct/src` still occur in the 6.43.1
header.

The §4 **S6** question — whether nativeshvc is behaviourally compatible with the
revision the port was developed against — **remains open**. Symbol presence is
not behavioural verification, and neither corpus is built or run. The delta audit
is in [CORPUS-UPDATE-NSHVC-9f26b1e-4bd88999.md](CORPUS-UPDATE-NSHVC-9f26b1e-4bd88999.md).