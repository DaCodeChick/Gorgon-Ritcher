# R2 Closure Readiness Assessment

| Field | Value |
|---|---|
| Document | R2 closure readiness |
| Purpose | Give the owner a complete, honest basis for an R2 disposition |
| Status | **Ready for review** — with declared partials |
| Corpus | `CT@f7e8a6a` (active), `CT@6d93df1` (historical pin), `NSHVC@9f26b1e` |

## 1. What R2 set out to do

Recover the original game's systems, data formats, algorithms and behavioural semantics well
enough to design a hardware-independent engine — **"preserve the game, not the machine."**

## 2. Where it stands

**24 package files, 343 requirements**, plus `PKG-XSUB` discharged by
`CROSS-SUBSYSTEM.md`.

| Disposition | Count | Meaning |
|---|---:|---|
| **Recovered** | **14** | Semantics complete **within the package's declared scope** |
| **Partial** | **10** | A **named, bounded** remainder in each package |
| **Served separately** | 1 | `PKG-XSUB`, discharged by `CROSS-SUBSYSTEM.md` |

**The partial ten:** BFORM, STATE, EAI, BSCRIPT, ITEMS, MENU, WORLD, RENDER, CINEMA, AUDIO.

**The recovered fourteen:** RNG, TIMING, EVENT, HIT, BARRIER, ASTR, HEAL, LEVEL, SPOILS, TECHS,
PROG, SAVE, SCROLL, PALETTE — plus `PKG-XSUB` served by the cross-subsystem register.

**Partial is not blocked, and partial is not complete.** Every partial names its remainder as one
of: an evidence class (E3/E4), an open question, or an area explicitly not examined. None is
open-ended, and none is presented as finished.

## 3. Scope decisions applied

| ID | Decision | Effect |
|---|---|---|
| **OD-R2-06** | PKG-RENDER split **by kind, not by layer** | Scripted presentation recovered; PPU/VRAM/OAM recorded as `HW-MECH`. Inherited by PKG-CINEMA, PKG-PALETTE, PKG-SCROLL |
| **OD-R2-07** | PKG-AUDIO S-CPU side recovered, driver as documentation only | 23 routines recovered; 152 driver routines descoped |

Both were put to the owner before work began, against measured surface counts rather than
impression.

## 4. Cross-cutting results

These are findings that changed a previously recorded model, not just additions.

| Finding | Corrects |
|---|---|
| **Five interpreters, not three** | The model carried in PKG-TIMING and PKG-EVENT. R1's `GR-R1-009` stands — narrower, not wrong |
| **Interpreters #2 and row 27 are producer and executor** | Any reading of them as peers or duplicates |
| **Only `draw_place` is written back at battle end** | `GR-R1-010` |
| **The hit roll precedes the strength draw** | REQ-HIT-012 |
| **The RNG clears its divide high bytes; the poison path does not** | The reading of the poison dividend as conventional |
| **`saved_rounds`' handshake lives in the save routine** | Q28 — it is not a progression-system routine |
| **Standing members receive whole experience; reserves get ¾ and one level** | PKG-LEVEL's earlier framing |
| **Two number-rendering paths exist** | Any assumption of one |

## 5. Open questions — consolidated

**Retained, none closed by assertion.**

| ID | Question | State | Where |
|---|---|---|---|
| **Q11** | Scanline budget details | Narrowed | PKG-TIMING |
| **Q14** | Battle script **format** | **Narrowed** — command space recovered, encoding E4-blocked | PKG-BSCRIPT |
| **Q24** | Where is a technique's **effect** scaled? | Open — cost recovery does not answer it | PKG-TECHS |
| **Q25** | Can MP go negative in play? | Open | PKG-TECHS |
| **Q26** | Do the `u8` counters wrap correctly at 256? | Open — **contrasted** with PKG-SAVE's saturating `u16` | PKG-PROG, PKG-SAVE |
| **Q27** | Does New Game+ keep levels and experience? | Open | PKG-PROG |
| **Q28** | Other uses of `saved_rounds`? | **Partly answered** — handshake located in the save routine | PKG-SAVE |
| **Q29** | Ailment bits `0x40`, `0x20`, `0x10` | **S6** — inferred names are not source-derived | PKG-STATE |
| **Q30** | Are timer slots 6 and 7 used? | Open | PKG-STATE |
| **Q31** | Assembled poison dividend in play | **Reopened** — not the `wr8` question | PKG-STATE |
| **Q32** | The four-way action draw | **Bounded negative result** — no such draw exists in the corpus | PKG-BSCRIPT |
| **Q33** | What does the readiness check test? | Open | PKG-EAI |
| **Q34** | Enemy script format | Open — same E4 block as Q14 | PKG-EAI |

## 6. Open verification activities

| ID | Activity | Class | Note |
|---|---|---|---|
| **VER-040** | Caller order of accuracy, evasion, hit roll | **E1** | statically traceable, not done |
| **VER-042** | What `battle_product_high` holds in play | **E1** | **partially advanced** — the RNG path is traced |
| **VER-043** | Which battle callers leave the scratch dirty | **E1** | opened this phase |
| **VER-038** | Perfect attacker still misses ~1% | **E3** | **blocked — needs execution** |
| **VER-041** | Is helpful bit `0x01` ever set by content? | **E4** | **blocked — ROM content** |
| **VER-012/020/021/022** | RNG index ranges, table permutations, idle cadence, demo reachability | **E4/E3** | blocked |

**Four E1 activities remain genuinely available.** They need no ROM and no execution — only
reading. **That is the largest block of work R2 could still absorb without new inputs.**

## 7. What is blocked, and why

| Class | Count | Blocked on |
|---|---:|---|
| **E3** | 3 | **Execution** — neither corpus may be built or run |
| **E4** | many | **ROM-resident data** — growth tables, experience thresholds, loot tables, `tech_costs`, tile properties, font bitmaps, scene definitions |

**E4 is a hard boundary, not a research failure.** OD-R0-02 forbids independent ROM acquisition,
so these findings stay blocked until the owner supplies dumps.

## 8. Provenance and corpus compliance

| Check | Result |
|---|---|
| Byte-identical corpus source lines across all 32 research documents | **0** |
| Fenced C blocks | **0** |
| Commit messages containing reconstructed source | **0** (617 lines checked) |
| `chronotrigger` working tree | **pristine** |
| `nativeshvc` working tree | **pristine** |
| Upstream code copied | **none** |
| nativeshvc used as dependency | **no** — research access only, per OD-R0-03A |

## 9. Repeated method failures, and what they teach

Recorded because they recurred and shaped the discipline:

| Failure | Lesson |
|---|---|
| A stale-state claim published then withdrawn | Methods must be traced to a consumer, not assumed |
| "Unbounded" implying reachability | **Say what the code does, not what it permits** |
| A scan matching only literals, missing symbolic arguments | **Verify the scan, not just the result** |
| Enumerated states labelled "reachable" | Reachability must be established, not inferred |
| The coverage matrix going stale in eleven rows | **A register nobody re-reads is worse than none** |
| Three packages showing missing dispatch tables | **The reconstruction's gaps are systematic** |

## 10. Honest statement of what R2 does and does not establish

**Established:** the arithmetic, control flow, state semantics, command spaces and interfaces of
the recovered systems — statically, from the reconstruction, with evidence classes stated per
claim.

**Not established:**
- Anything requiring execution. **No claim in R2 is runtime-verified.**
- The contents of ROM-resident data.
- Whether inferred names (Q29) match the original's intent.
- Whether the reconstruction is complete — three dispatch tables are provably absent.

**The reconstruction is evidence, not the ROM.** Where it is silent or internally inconsistent,
this project says so rather than filling the gap. Several findings above are **discrepancies
between comment and code** (PKG-WORLD's "four tiles", PKG-PALETTE's `u8[12]` versus "eight
animations", PKG-HIT's exclusivity) recorded rather than smoothed over, per `GR-R1-017`.

## 11. Recommendation

**R2 is ready for formal closure review**, on the basis that:

1. every planned package is addressed and its remainder named;
2. scope was set by owner decision against measured evidence, not assumed;
3. no partial is presented as complete;
4. provenance and corpus constraints hold without exception.

**If the owner wants more before closure**, the four **E1** activities in §6 are the highest-value
remaining work — available now, requiring no ROM and no execution. **Otherwise the E3/E4 items
cannot advance without new inputs**, and further R2 effort would be re-reading rather than
recovering.