# PKG-CEVT — Field Events, Scripts, Dialogue and Localization

| Field | Value |
|---|---|
| Package | **PKG-CEVT** |
| Phase | R3 |
| Source | `CT@f4e5f42038dc3b1c8fbc3a8276f394045cc90602` (v1.4 ancestor `f7e8a6a`; delta is native video rendering only) |
| Evidence | **S1 / S2 — static**, plus **E4 US ROM** in §10. Nothing executed. |
| Status | **closed for US static scope, with carry-forwards** — see §9 and §11 |

## 1. Scope and method

Recover the content semantics of field events, object and scene scripts, dialogue and localization,
and reconcile them with the **five interpreter families** established during R2.

**A shared encoding convention does not establish shared execution semantics.** The five families are
kept separate throughout, and are not collapsed into a common model because their instruction bytes
look alike.

## 2. The five interpreter families — reconciliation

R2 established five interpreters. This package states what is now known about each, and what is not.

| # | Family | Command space | Content container | State |
|---|---|---|---|---|
| 1 | **Field event** | 224 implemented IDs (219 fixed-length + 5 variable-length); 32 unused | per-world script blocks, unpacked to a fixed offset | **container and addressing recovered**; dispatch table `EventCommand` recovered and ROM-verified (R3) |
| 2 | **Object / scene** | `$FF` subcommands `0x00`–`0x0F` (scene) and `$90`–`$A3` (special) | scene script sections with a start table | **dispatch recovered** — `SceneScriptCommands` (16) and `EventSpecialCommand` (20), both ROM-verified (R3) |
| 3 | **Battle script** | 23 actions | enemy script sections | recovered in R2; **container not re-examined here** |
| 4 | **Screen presentation** | 122 opcodes | screen script sections | recovered in R2; dispatch table `BattleGfxScreenOpcode` recovered and ROM-verified (R3) |
| 5 | **Animation** | 71 commands | animation script sections | recovered in R2; **container not re-examined here** |

**The nibble-dispatch pattern is observed in family 2 only**, and R2 found nibble semantics in family
4. Families 1, 3 and 5 have not been examined for it. **It is not established as a convention across
the five**, and even where the encoding matches, execution semantics may not.

## 3. Script containers and the three address spaces

This is the most consequential finding in the package.

A script's internal references are **not** addresses into the bytes the converter holds. Three
spaces are in play:

| Space | Meaning |
|---|---|
| **Stored** | where a world's decompressed scripts sit in the extracted data |
| **Unpacked** | the base address a script's references are *written against* |
| **Work RAM** | the full address a script actually names, work-RAM base plus the unpacked base |

**A script says "work RAM at such-and-such"; the bytes live at a stored offset.** The converter must
maintain the mapping in both directions — translating an outbound reference back to storage, and a
stored position forward to what the script expects.

**Consequence for conversion:** script content is **not position-independent**. Any conversion that
relocates script bytes must also rewrite their internal references, or resolve them into a form that
carries no address at all. This is the concrete form of the relocation question R3 must answer, and
it is not a formatting detail.

### Instruction boundaries are computed, not tabulated

Most instructions have a fixed length. Several compute it from their own kind nibble or operand, so
**the container cannot be walked by a fixed stride** and cannot be pre-sized from the command space
alone.

### Branch targets are discovered by traversal

Entry points are read from a start table; control flow is then followed to find every reachable
instruction boundary. **This is static reachability.** It establishes what execution could reach, not
what a player can reach.

### Shared fragments and unused content

Scripts share fragments, and the traversal is per-world. Whether any shipped fragment is shared
across worlds was ROM-checked in §10: the 513-entry pointer table repeats 20 pointer values
(466 distinct), so sharing is real at the block level; whether *fragments within* distinct blocks
are shared was not measured. Unused content is likewise answered only for the candidate
population in §10.

## 4. Extraction and relocation transformations

| Transformation | Observed |
|---|---|
| Decompression | at extraction, per block |
| Address rebasing | script references translated between the three spaces |
| Operand substitution | an operand naming a **named constant** is replaced by that constant's value |
| Slicing | a caller needing part of a block still decompresses the whole |
| Validation | **an instruction no script uses is a hard error**, not a silent skip |

**The last is worth isolating.** The tool refuses to proceed if a command it knows about appears in no
script. That is a *coverage* assertion about the shipped data in one direction: it proves the tool's
command table is not merely speculative, without establishing that the table is complete.

### `field_side_patches.py` — map scenery, not script patching

Read during R3 reconciliation: the module is **data tables** (`SIDES`, `ENDS`) consumed by
`field_sides.py`, describing where scenery beside narrow places is cut from other maps with the
same art and how pieces are joined. It is not a script patch or a per-script correction list.
Its size therefore says nothing about script-content regularity; the earlier agnosticism was
unwarranted. It belongs to PKG-CFIELD (map presentation), not to this package. **Disposition:
carried to PKG-CFIELD.**

## 5. Dialogue and localization

### Text is organized into numbered lists

**26 dialogue text lists**, each described by a US address, a Japanese address, and a count.

| Measure | Value |
|---|---:|
| Text lists | **26** |
| Total text entries | **4,475** |
| Entries per list | **39 – 256** |
| Lists at the **same address** in both regions | **3** |

**Three lists name the same address in both regions** (`0xF70000`, `0xF701B2`, `0xF9B000`). That
establishes only that the converter selects one address for both regions; it does **not** show
the bytes are identical, since the two ROMs are different images. Treat it as an address-pair
coincidence in the table, not as byte-identity evidence.

### A script reaches text by list number, not by address

Command `$B8` supplies **the list's address** (a 24-bit operand), and the converter resolves
that address through the list table to a list number. **Scripts therefore reference dialogue
through an address that resolves to an index**, not through a raw text offset. Renumbering a
list would break every reference to it — the same hazard as DEP-001, one level up. (ROM-checked
in §10: all 443 `$B8` occurrences in candidate scripts resolve to one of the 26 listed addresses.)

### Section naming is dynamic

Each list emits its own section, named by interpolating the list number. These are among the
**fourteen dynamically-named call sites** the AST pass identified, and they are why the section count
cannot be bounded statically.

### Language selection is a build-time decision

Region selection resolves an address pair at extraction. **Language is not a runtime property of the
converted content in this model** — it is chosen before emission.

**Distinguished:** *language* differences (English versus Japanese text) are carried by the address
pair; *regional gameplay* differences are the separate concern of the version-conditional selector
studied in PKG-CONV. **They are not the same mechanism and must not be merged.**

### Upstream restoration

`restored/` is a parallel subsystem for **re-presenting dialogue text** (from American, DS and
Japanese sources, with editorial decisions and markup), not a second script interpreter. Its
`dialogue.py` builds restored text from three sources and a decisions table; it does not execute
field-event scripts. What it restores is therefore a localization/typography question, not a
script-semantics one. **Disposition: carried to PKG-CSTAT/PKG-XREQ as localization provenance;
not a PKG-CEVT blocker.** Whether upstream found extraction insufficient for text is still
untested and is not treated as a finding.

## 6. Content preservation requirements

### REQ-CEVT-001 — Scripts carry references that must survive relocation

**Essential.** Script content contains work-RAM-referenced targets resolved against a fixed base. A
conversion that moves script bytes must rewrite those references or eliminate the address entirely.
**Evidence:** source-derived; ROM-checked for the candidate population in §10.2.
**Preservation significance:** load-bearing — get it wrong and content resolves to the wrong place.

Address-bearing operands are classified by **semantic responsibility**, not by byte shape:

| Operand class | Commands | Responsibility |
|---|---|---|
| Dialogue-list address | `$B8` | selects which numbered text list subsequent show/ask commands index into; carries no text offset |
| Memory address | `$48`–`$4E` | names a variable or field in work RAM; the converter classifies it against a place table, but the handler itself takes a raw address |
| Script position | `$10`–`$18`, `$1A`, `$27`, `$28`, `$C9`, `$CC`, `$CF`, `$D2` (jump-family) | a distance from the instruction's own position, not an absolute address |
| Text number | `$BB`, `$C0`–`$C2` | an index into the list selected by `$B8`, not an address |

A conversion that rewrites addresses must therefore distinguish *which* address it is rewriting;
a single address-rebasing rule applied to all 24-bit operands would corrupt jump distances and
text indices.

### REQ-CEVT-002 — Instruction length is content-dependent

**Essential.** Several instructions compute their length from a kind nibble or operand. Containers
cannot be walked by fixed stride, and section sizes cannot be precomputed from the command space.
**Evidence:** source-derived.

### REQ-CEVT-003 — Dialogue is addressed through an index table

**Essential.** Scripts reference dialogue by list number; the number resolves to content. The index
is part of the content contract. **Evidence:** source-derived.

### REQ-CEVT-004 — Regional text is a pair, and may coincide

**Essential.** Text is described by a region-address pair and a count. Three lists share one address
across both regions. **Language divergence is representable as content identity where it exists.**
**Evidence:** source-derived.

### REQ-CEVT-005 — A known instruction absent from content is an error

**Advisory.** The tool refuses to emit if a command it knows appears in no script — a coverage
assertion in one direction only. **Evidence:** source-derived. **Not** evidence that the command table
is complete.

### REQ-CEVT-006 — Static reachability is not gameplay reachability

**Boundary.** Traversal establishes what execution could reach. It does not establish what a player
reaches, nor that any shipped reference is valid. **Evidence:** source-derived.

## 7. What this package does not decide

No decision is taken here on native script formats, intermediate representations, direct bytecode
translation, Luau integration, compatibility interpreters, serialization schemas, runtime APIs or
editor architecture.

**What the evidence says is:** script content is address-bearing and therefore position-dependent;
dialogue is index-addressed; regional text is a pair that may coincide. **What follows architecturally
from that is for the authorized decision phases.**

## 8. ROM-dependent blockers

| Question | Why blocked |
|---|---|
| Which of the 224 implemented field-event command IDs shipped scripts use | **resolved for the candidate population in §10 (US)** |
| Whether script fragments are shared across worlds | **partially resolved**: block-level sharing verified (§10); within-block fragment sharing unmeasured |
| Whether unused script content exists | **resolved for the candidate population in §10 (US)** |
| Whether any text reference resolves to an empty list | **resolved for the candidate population in §10 (US)** |
| Whether the ending's indexed place is present in shipped data | JP / runtime only — remains blocked for US static research |
| What `restored/` actually restores | **not blocked — unexamined**, and recoverable statically |

## 9. Coverage against scope — R3 disposition

| Area | State | Disposition |
|---|---|---|
| Script containers and boundaries | **recovered** (US, E4: §10.1) | closed for US candidate population |
| Entry-point tables | **recovered** (122,352 entries; 23,674 distinct positions) | closed |
| Address spaces and relocation | **recovered** | closed |
| Instruction-boundary identification | **recovered** — full length model enumerated (219 fixed + 5 variable) and ROM-tested | closed |
| Branch and continuation references | **recovered for intra-script control flow** (155,200 strict-reachable); inter-object calls and `$FF` scene handovers not followed | carry-forward: call-graph recovery needs object-identity model (PKG-EVENT) |
| Interpreter ownership per family | **recovered** — all five dispatch tables ROM-verified (`R3-DISPATCH-TABLES.md`) | closed |
| Object identity and lifecycle | **recovered in PKG-EVENT** (level stack, call semantics, preemptive levels) | closed by reference; not duplicated here |
| Persistent and transient state references | **partially recovered** — memory-operand categories ROM-validated (§10.3); widths, ownership, lifetime, aliasing open | carry-forward to PKG-STATE / PKG-EVENT; no SNES memory-map abstraction |
| Scheduling, suspension, resumption | **recovered in PKG-EVENT** (level stack, wait/resume contract; `$B2`, `$7B` modelled in traversal) | closed by reference |
| Cross-interpreter coordination | **partially recovered** — scene handovers identified as traversal boundaries; coordination semantics not fully traced | carry-forward to PKG-CFIELD / PKG-CINEMA |
| Dialogue containers and regional text | **recovered** (US, E4: 4,475 entries, all terminate) | closed for US; JP blocked (no ROM) |
| Control codes and variable substitution | **not recovered** — dispatch tables now ROM-verified, handler semantics open | carry-forward: text-control semantics (see §11) |
| Character-name substitution | **not recovered** | carry-forward with text-control work |
| Font and glyph dependencies | **partially recovered** — via R2's PKG-MENU | carry-forward to PKG-CART |
| Extraction and relocation transformations | **recovered** | closed |
| `field_side_patches.py` | **recovered** — map-scenery data tables, not script patching | carried to PKG-CFIELD |
| `restored/` | **recovered as localization re-presentation**, not a script subsystem | carried to PKG-CSTAT / PKG-XREQ |
| Validation and rejection | **recovered** | closed |
| Shipped-data coverage | **recovered for US candidate population** (§10); JP and gameplay-observed remain unverified | closed for US static scope; JP/runtime genuinely blocked |

**Disposition: PKG-CEVT is closed for its US static scope, with explicit carry-forwards.**
It is not marked complete as a whole: text-control semantics, variable/name substitution,
state ownership/lifetime, and inter-object call-graph recovery remain open, and JP or
runtime evidence is genuinely unavailable. Those items are assigned above rather than
held open indefinitely.

## 10. ROM-backed disposition (US, E4)

All figures below come from `verification/rom/analyze_field_scripts.py` against the pinned US
ROM, after the harness's 19 synthetic tests passed. **Every result is about the shipped data's
static shape. None is runtime evidence (S4), and population 7 (gameplay-observed) remains
unverified.**

### 10.1 Containers and cardinalities

| Measure | Value |
|---|---:|
| Script pointer table `0xFCF9F0` entries | 513 `u24` |
| Distinct pointers | 466 (20 values repeated; largest group 9) |
| Script numbers used by the first 496 place records | 496 distinct (every record names a different script number; maximum 512) |
| Script numbers not used by the first 496 records | 17 (24, 75–81, 102–110) |
| Skipped by the converter (US) | 8 (231–235, 320–322), all of them *used* by place records |
| **Candidate population** (used, not skipped) | **488** |

Decompression of the candidate population: **488/488 succeed**; unpacked sizes 104–5,882 bytes
(none above `0x1700`); at most 2 compression parts per block; all 488 use wide first-boundary
mode and none differ between the two boundary readings. Object counts range 1–64.

The 25 non-candidate pointers behave differently, and that difference is informative:

- Index 24 decompresses (109 bytes) but is referenced only by place records 496–511, which the
  script filter does not consult. It is not "unused" in an absolute sense.
- The other 16 unreferenced indices and all 8 skipped indices **fail decompression as packed
  blocks** (their pointers land on zeroed or unrelated data). Decompression failure proves the
  pointer does not hold a valid packed block under this codec; it does not prove the bytes are
  garbage in every interpretation.

Entry tables: 122,352 `u16` entries across the candidate population (16 slots per object),
23,674 distinct positions; every script's table contains repeats, and only 372 of 488 tables are
monotonic. Entry aliasing is structural (many slots default to one position), not padding.

### 10.2 Instruction boundaries and traversal

Boundaries were computed with the recovered length model (219 fixed-length commands plus the
five variable-length ones) from entry points only. Strict traversal visited **155,200
instructions**; converter-style traversal (continuing past `$FF` scene handovers) visited
155,231 — a difference of 31 instructions, all downstream of scene handovers. Both models see
the same 220 distinct implemented command ids. (An earlier harness revision visited 155,465
by falling through `$B2` (stay here forever, which never advances); that over-approximation
is corrected: `$B2` now stops the linear walk in both models.)

**Structural vs conservative populations.** The 155,200 figure is *structural discovery*:
fall-through past `$00` is walked, as the converter does, to find function bodies. In
execution `$00` resumes a saved caller position (PKG-EVENT §2) and never falls through.
The conservative population (stop at `$00`) visits **119,830** instructions; 35,370
positions are discovered only via `$00` fall-through. Those are structural boundaries,
not proof of execution reachability. Entry points and branch targets into the
function-pointer header are rejected explicitly (none occur in shipped data), and one
shipped overlapping boundary is established (script 374: a jump lands on a `$77` operand
byte, decoded as `$17`).

Problems found, and what they mean:

| Problem | Occurrences | Interpretation |
|---|---:|---|
| `entry_past_end` | 11 scripts | entry value equals the last byte of the unpacked block — a sentinel-style entry, not a decode error |
| `fallthrough_past_end` | 445 | **all 445 are immediately after a final `$00` return** — the normal terminal signature of a block ending in a return, not an anomaly |
| `unknown_command` / `truncated_command` / negative or jump-past-end targets | **0** | no unreachable-byte decoding was needed; no jump target was invalid |

The absence of `unknown_command` is a strong result: every instruction boundary reached from an
entry point decodes under the recovered length model. It does not prove the length model is
complete for bytes that are never reached (see §10.4).

### 10.3 Address-bearing operands and dialogue

- `$B8` (set text list): **443 occurrences, all 443 resolve to one of the 26 listed addresses**;
  all 26 lists are used. No unresolved or unlisted address occurs.
- `$48`–`$4E` (memory): **1,585 occurrences, all 1,585 classify** into the 34 converter memory
  places, and all 34 places are used. Note this validates the converter's whitelist against
  shipped data; it is not evidence the original handlers restricted themselves to those places
  (they take raw addresses).
- Show/ask commands (`$BB`, `$C0`–`$C2`): 5,594 occurrences in 334 scripts; every such script
  sets exactly one list, and **0 text numbers exceed their list's count**. No script mixes lists.
- Dialogue lists: 4,475 entries total; all 4,475 texts terminate under the text-code model;
  pointer lists are monotonic in every list; 59 entries are duplicate pointers (4,416 distinct
  of 4,475; e.g. list 16 has 256 entries but 200 distinct pointers). Duplicate pointers are
  shared text, not corruption.

### 10.4 Command coverage, by population

| Population | Count | Status |
|---|---:|---|
| 1 Representable (byte values) | 256 | ROM-verified dispatch |
| 2 Dispatchable (non-unused handler) | 224 | ROM-verified |
| 3 Documented in corpus | 224 distinct command ids | source-derived |
| 4 Handler-recovered in corpus | 224 | source-derived |
| 5 Shipped-stream-observed in candidate population | 220 distinct ids | **E4** |
| 6 Statically reachable from entry points | 220 distinct ids | **E4** (strict and converter models agree) |
| 7 Gameplay-observed | — | **unverified** — requires original-game execution, not authorised |

The 4 implemented commands never statically reached are $3B (`EventIfDashPressed`),
$3C (`EventIfConfirmPressed`), $5D (`EventAddByte`), and $7B (`EventJumpBySpeed`). They may
occur in the game's own scripts, in non-candidate blocks, or beyond a strict-model stop.
Populations 5 and 6 coincide here because every observed instruction was observed *via* a
reachable boundary; the distinction is kept because it is not a tautology in general.

### 10.5 Compression behaviour

Field scripts use at most 2 parts per block and all 488 candidates read cleanly under one
boundary mode. This is a property of *this* content domain only; it does not generalise to
other compressed domains in the ROM, and the harness rejects non-terminating or out-of-bounds
blocks rather than assuming the pattern.

### 10.6 What §10 does not settle

JP applicability of any figure here (no JP ROM); runtime behaviour of any handler (no
Execution); whether the 4 unreached commands execute in play; within-block fragment sharing;
and the semantics of object slots, state, and scheduling. Those remain as recorded elsewhere.
## 11. Carry-forward register

| ID | Item | Owner package | Missing evidence |
|---|---|---|---|
| CEVT-CF-01 | Text-control handler semantics (menu `tbl_C2EFD4`, world `TextCode`) | PKG-CEVT (continuation) / PKG-CART | **World side recovered in §12**; menu-side handler semantics remain |
| CEVT-CF-02 | Variable and character-name substitution in dialogue | PKG-CEVT (continuation) | **Recovered in §12**: insert-list numbers; slot/nickname/item/craft substitution |
| CEVT-CF-03 | Memory-operand state identity: width, ownership, lifetime, aliasing | PKG-STATE / PKG-EVENT | Handler-level recovery; US ROM available |
| CEVT-CF-04 | Inter-object call graph (calls resolved by object identity, not followed by traversal) | PKG-EVENT | Object-identity model join with traversal |
| CEVT-CF-05 | Scene-handover coordination (`$FF` < `$90`) | PKG-CFIELD / PKG-CINEMA | Scene-script entry tracing |
| CEVT-CF-06 | JP dialogue, dispatch applicability, command usage | genuinely blocked | JP ROM (not supplied) |
| CEVT-CF-07 | Gameplay-observed command coverage (population 7) | genuinely blocked | Original-game execution (not authorised) |
| CEVT-CF-08 | Field-side scenery patch semantics | PKG-CFIELD | Map-presentation recovery |
| CEVT-CF-09 | Regional sharing behaviour (3 same-address lists) | PKG-XREQ | JP ROM for byte-level comparison |

## 12. Text-control semantics (recovered from verified dispatch tables)

The world text-code dispatch (`TextCode`, 33 entries, ROM-verified)
is indexed by `(code - 1) * 2` for codes `0x01`–`0x21`. The reader
(`WorldTextReadNext`) treats bytes `>= 33` as common words (a list
gives the word's address; first byte is its length) and lower bytes
as codes. Recovered handler groups:

| Code(s) | Handler | Semantics |
|---|---|---|
| `0x01` | `TextCodeStop` | end of text |
| `0x02`, `0x03` | `WorldTextSayWideLetter` | wide letter |
| `0x04` | `TextCodePause` | pause; duration from following number, caller waits |
| `0x05`–`0x0C` | `TextCodeStop` | stop variants (new line / new page / wait for button) — reason carried by the code itself |
| `0x0D`–`0x0F` | `TextCodeNumber8/16/24` | inserts: decimal (no leading zeros) or hex (switch-dependent); 24-bit always decimal; values come from an inserts list |
| `0x10` | `WorldTextNothing` | no-op |
| `0x11` | `WorldTextSayNumberedMember` | party member by number |
| `0x12` | `WorldTextExtraCode` | extra code |
| `0x13`–`0x19` | `WorldTextSayCharacter` | character by slot |
| `0x1A` | `WorldTextSayFirstNickname` | first nickname |
| `0x1B`–`0x1D` | `WorldTextSayPartyMember` | party member |
| `0x1E` | `WorldTextSaySecondNickname` | second nickname |
| `0x1F` | `WorldTextSayItem` | item name |
| `0x20` | `WorldTextSayCraft` | craft name |

Variable substitution is therefore **insert-list driven**: numeric
codes consume bytes/words/triples from a separate inserts list,
not from the text stream. Character-name substitution is by
character slot, nickname (first/second), party position, item, or
craft. The menu table (`tbl_C2EFD4`, 16 entries) is the parallel
menu-side dispatch; its handler semantics follow the same pattern
and are recorded in PKG-MENU. Presentation timing (pause
durations, page/button waits) is caller-side, not handler-side.
