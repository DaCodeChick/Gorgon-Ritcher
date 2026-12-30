# R2 Formal Closure Audit

| Field | Value |
|---|---|
| Document | R2 formal closure audit |
| Auditor | Research agent |
| Scope | R2 — hardware-independent semantic recovery |
| Method | **All inventory counts derived mechanically from the documents**; no figure is carried forward from a prior report |
| Corpus | `CT@f7e8a6a` (active), `CT@6d93df1` (historical pin), `NSHVC@9f26b1e` |
| **Recommended disposition** | **CONDITIONAL PASS** |
| Authority | **R2 CLOSED — CONDITIONAL PASS** (owner disposition). The requirements baseline is not frozen. **R3 is authorised.** |

## 1. Method and its limits

Counts in this audit were produced by parsing the documents at audit time. **Two counts reported
to the owner earlier in R2 were wrong** — a requirement total (337, actually 343) and a
recovered/partial split (12/12, actually 14/10). Both were asserted rather than derived. That
failure is the reason this audit derives everything, and it is recorded as finding **F-01**.

**What this audit cannot establish.** Nothing here was verified against the original game. The
corpus is a *reconstruction*; where it is silent or self-contradictory, this audit records the
contradiction rather than resolving it.

---

## 2. Mechanically derived inventory

| Quantity | Value | Derived by |
|---|---:|---|
| Package files | **24** | `ls packages/*.md` |
| Requirement rows | **343** | parse of `^\| \*\*REQ-` |
| Duplicate requirement IDs | **0** | cross-file ID set comparison |
| Packages absent from the coverage matrix | **0** | matrix cross-check |
| Verification activities | **37** | parse of `^\| \*\*VER-` |
| Distinct questions referenced | **16** | `Q11`–`Q34`, non-contiguous |
| Research documents | **34** | recursive glob, **including this audit** |

### Evidence-state distribution (343 requirements)

| State | Count | Meaning |
|---|---:|---|
| **S1** | **316** | statically established |
| **S2** | **6** | statically derived |
| **S6** | **11** | unresolved behavioural question |
| **S3** | **0** | upstream-reported only — correctly unused for project inference |
| **S4** | **0** | executed — **per-activity only, never a package-level claim** |
| S5 | **0** | inference needing runtime confirmation — unused |
| **—** | **10** | **no state**: all ten are `LIMITATION`-class rows recording scope, not behavioural claims |

**316 + 6 + 11 + 10 = 343.** ✓

**An earlier version of this table was wrong in three ways** — it reported S1=320, S2=7, S5=2,
summing to 340 and omitting the ten limitation rows. The error came from a loose pattern that
matched state tokens anywhere in a row rather than reading the state cell. Corrected.

**S4 = 0 across all packages is the single most important number in this table.** No requirement
is asserted on the basis of running anything.

---

## 3. Requirement completeness, consistency and traceability

**Completeness.** Every requirement row carries an ID, statement, class, evidence reference and
state. All 24 packages have a requirements table. No package is absent from the coverage matrix.

**Consistency.** Requirement ID prefixes match package names in **23 of 24** packages.

**F-02 — traceability defect.** `PKG-TECHS` defines `REQ-TECH-NNN`, breaking the mechanical
package↔ID correspondence every other package maintains. The R2 plan specifies `REQ-<SUBSYSTEM>-<NNN>`,
so `TECH` is arguably a legitimate subsystem code — but it defeats the check that caught the
missing tables. **Corrective action: rename at the next documentation touch, not now** — renaming
would break existing citations for no behavioural gain.

**Traceability of cross-references.** 15 packages cite requirements defined in *other* packages
(e.g. `PKG-HEAL` cites `REQ-RNG`). These are legitimate cross-references, not mislabelled rows;
they were separated from row definitions before this check was run.

---

## 4. Package dispositions and outstanding obligations

**14 recovered, 10 partial, plus `PKG-XSUB` served by `CROSS-SUBSYSTEM.md`.**

Every partial names its remainder. The four kinds of remainder are **kept distinct**, because
conflating them is how a package comes to look complete:

| Kind | Definition | Example |
|---|---|---|
| **Unexamined scope** | Code exists and is readable; simply not read yet | PKG-CINEMA's individual scenes |
| **Partially recovered** | Read, but only part of the subsystem | PKG-RENDER: opcodes recovered, table absent |
| **Blocked verification** | Needs ROM or execution — **not** more research | VER-041 (E4), VER-038 (E3) |
| **Authorised exclusion** | Excluded by owner decision | PPU/VRAM/OAM under OD-R2-06 |

| Package | Disposition | Named remainder | Kind |
|---|---|---|---|
| RNG, TIMING, EVENT, HIT, BARRIER, ASTR, HEAL, LEVEL, SPOILS, TECHS, PROG, SAVE | **Recovered** | verification activities only | blocked |
| **BFORM** | partial | seven areas | unexamined |
| **STATE** | partial | Q29, Q30, Q31 | blocked |
| **EAI** | partial | condition files unread; scoped negatives | unexamined |
| **BSCRIPT** | partial | encoding | blocked (E4) |
| **ITEMS** | partial | item data | blocked (E4) |
| **MENU** | partial | row 10; code table | unexamined + blocked |
| **WORLD** | partial | map data | blocked (E4) |
| **RENDER** | partial | dispatch table; composition | blocked + **excluded** |
| **CINEMA** | partial | individual scenes | unexamined |
| **AUDIO** | partial | `0x40`–`0x6F`; driver | unexamined + **excluded** |
| SCROLL, PALETTE | **Recovered** | within OD-R2-06 scope | — |

---

## 5. Cross-subsystem semantic consistency

### 5.1 Interpreter relationships — reconciled

**Five interpreters, not three.** The earlier model was wrong and is corrected across the
affected documents.

| # | Interpreter | State | Command space |
|---|---|---|---|
| 1 | Field event | queue + levels + budget | not a byte command space |
| 2 | Object / scene script | 16 work words per object | 16 (`$F0`–`$FF`) |
| 3 | Battle script | prepared-action slot per enemy | 23 (`0x00`–`0x16`) |
| 4 | Screen script | `0x7E0040`, 2 records | 120 |
| 5 | Animation script | `0x7E00E6` | 71 |

**#2 and row 27 are producer and executor**, verified: the object-script commands `$FA`/`$F9`/
`$F8`/`$F7` write the very task lists the scene system consumes.

**R1's `GR-R1-009` stands unamended** — narrower in scope, not incorrect. R1 is closed and only
provenance amendment was authorised.

### 5.2 Shared arithmetic state — the residue

The battle scratch is shared, and **the sharing is asymmetric**:

| Routine | Clears `battle_product_high`? |
|---|---|
| `BattleMultiply` | **yes, unconditionally, at entry** |
| `BattleDivide` | **no** — consumes it as the 32-bit dividend's upper word |

**That asymmetry is the whole of the residual risk in this area.** A multiply followed by a
divide yields a dividend up to 2¹⁶ times larger than intended when the product exceeded 16 bits.

**Established safe:** `scale_figure` (product ≤ 2550, so the high word is 0 — provably).
**Established affected in structure:** `BattleTimerPoison` (sets the divisor's low byte only,
never touches the high word). **Not determinable:** the remaining sites, which depend on runtime
operand magnitudes.

### 5.3 Scheduling — consistent

Three separable bounds (PKG-TIMING), a frame deadline at scanline 72, and scenes waiting on the
vertical blank (PKG-CINEMA) all agree. **No contradiction found.**

### 5.4 RNG consumption — six patterns, one stream

| Pattern | Package |
|---|---|
| Unconditional | ASTR |
| Unconditional-scaled-bound | HEAL |
| Remainder-gated | HEAL |
| Short-circuited | SPOILS |
| Rejection-sampled, no explicit bound | EAI |
| **Conditional on a flag bit** — forced draws | RNG (REQ-RNG-016/017) |

**Consistent, with one caveat recorded in PKG-EAI:** equal selection buckets establish the
*mapping*, not the uniformity of the underlying generator.

---

## 6. Compliance with OD-R2-06 and OD-R2-07

| Package | `HW-MECH` rows | Compliant |
|---|---:|---|
| PKG-RENDER | 5 | ✓ — composition excluded, scripts recovered |
| PKG-SCROLL | 3 | ✓ — edge drawing recovered, video addresses excluded |
| PKG-PALETTE | 2 | ✓ — animation recovered, CGRAM excluded |
| PKG-AUDIO | 2 | ✓ — S-CPU recovered, 152 driver routines excluded |
| PKG-CINEMA | 0 | ✓ by reason — scene structure involves no composition |

**No hardware mechanism was recovered where it was excluded, and no excluded item was quietly
re-admitted.** OD-R2-07's evidence caution (upstream driver documentation is tier 5, no authority
on behaviour) is restated inside PKG-AUDIO itself rather than only in the plan.

**Both decisions were taken before the work began**, against measured surface counts — 1,680
routines for PKG-RENDER, 152 of 175 for the audio driver.

---

## 7. Verification classifications — the distinction that matters

**F-03 — this is the audit's central epistemic point.** Two things are routinely confused and
must not be:

| | Independently executed model | Original gameplay verification |
|---|---|---|
| What runs | **my own harness** | the game |
| What it proves | the **arithmetic is what I claim it is** | **the game behaves that way** |
| Evidence class | **E2** | **E3 / E4** |
| Status in R2 | **one harness exists** (`verification/hit_chance/`) | **none — blocked** |

**Executing a model validates my reasoning about the corpus. It says nothing about the original
game.** The hit-chance harness proved the aggregate formulas against bounded brute force; it did
**not** establish that Chrono Trigger behaves so.

**S4 = 0 across all 343 requirements** confirms no package-level claim crosses this line. The
harness work is confined to per-activity verification.

**Residual risk:** a reader may take "verified" to mean "confirmed against the game". It does not,
anywhere in R2.

---

## 8. Actionable versus genuinely blocked

**F-04 is material.** It was listed as a positive finding; the claim was wrong, and the corrected
state — one E1 activity still open — is a real obligation carried into R3, not a resolved matter.

**F-04 — corrected during closure.** This audit first reported zero actionable E1 activities.
That was wrong: the first parse could not read an evidence class out of a heterogeneous table.
Normalising the register (§2 of the owner's closure corrections) found **two** — VER-011 and
VER-014. VER-014 is now resolved; VER-011 is carried to R3 with a bounded disposition.

| Class | Count | Activities |
|---|---:|---|
| **E1 — actionable** | **0** | — |
| Partially resolved | 2 | VER-036, VER-043 (remainder E3) |
| Resolved | 3 | VER-037, VER-040, VER-042 |
| Retracted | 1 | VER-039 (premise wrong) |
| **E3 — needs execution** | 6 | VER-025, 026, 030, 034, 035, 038 |
| **E4 — ROM content** | 10 | VER-020, 022, 023, 024, 027, 028, 029, 032, 033, 041 |
| Upstream ROM-dependent | 6 | VER-001…006 |
| **Unclassified** | **10** | **F-05** |

**F-05 — documentation defect.** Ten register entries carry prose ("done in part", "source
silence") where an evidence class belongs. **These are not open work** — they were classified in
earlier phases — but they cannot be counted mechanically, which is how this audit nearly
mis-reported the E1 total on its first pass. **Corrective action:** reclassify at the next touch,
preserving the prose.

**Nothing actionable is being left behind.** That is what makes closure defensible.

---

## 9. Provenance compliance and corpus integrity

| Check | Result |
|---|---|
| Byte-identical corpus source lines, 34 documents | **0** |
| Fenced C blocks | **0** |
| Commit messages containing reconstructed source | **0** (617 lines checked) |
| `chronotrigger` working tree | **pristine** |
| `nativeshvc` working tree | **pristine** |
| Upstream code copied | **none** |
| nativeshvc as dependency | **no** — research access only (OD-R0-03A) |
| Corpora executed, built or modified | **no** |

**One hazard recurred and is recorded as F-06.** The poison-dividend error (§10) arose from
reading a slot **by name** rather than **by address**: `record_weapon` at `0x7E0029` *is* the
dividend's high byte. The same aliasing was correctly identified in PKG-RNG (REQ-RNG-018) and
then missed in PKG-STATE. **An address outranks a name** — a principle this project states and
failed to apply.

---

## 10. Findings

| ID | Finding | Severity | Corrective action |
|---|---|---|---|
| **F-01** | Two counts reported without derivation; both wrong | **material** | Done — all counts now mechanical |
| **F-02** | `PKG-TECHS` uses `REQ-TECH-`, breaking ID↔package correspondence | minor | Rename at next touch, not now |
| **F-03** | Model verification could be mistaken for gameplay verification | **material** | §7 states the distinction; S4=0 confirmed |
| **F-04** | ~~Zero E1 activities remain~~ — **CORRECTED: two were actionable (VER-011, VER-014)** | **material** | VER-014 resolved during closure; VER-011 open, bounded to R3. Material because a real obligation survives. |
| **F-05** | 10 register entries lack an evidence class | minor | Reclassify at next touch |
| **F-06** | A published claim was wrong: poison writes the **divisor** one byte wide, not the dividend. A 999-HP fighter's dividend is **999**, not 231 | **material** | **Done** — five places in PKG-STATE corrected; `REQ-STATE-007A` withdrawn; Q31 restated as E3 |
| **F-07** | Reconstruction gaps are systematic — three dispatch tables absent across three packages | noted | Carried to R3 |
| **F-08** | The "three interpreters" model was wrong; there are five | **material** | Done — reconciled across affected documents |

**F-06 is the finding that should weigh most.** A concrete, observable consequence — "poison does
not scale above 255 HP" — was published and is **false**. It was caught by tracing the addresses
during VER-043, not by review. That the correction came from doing the verification work rather
than auditing it is the strongest argument for having done the E1 activities before closing.

---

## 11. Residual risks

| Risk | Assessment |
|---|---|
| **No runtime confirmation anywhere** | **Highest.** Every claim is S1/S2. A systematic misreading of the reconstruction would be invisible to this project. |
| Shared arithmetic state | Bounded but real; the multiply-clears / divide-doesn't asymmetry is unresolved at runtime |
| Inferred names (Q29) | Ailment bit names are **not** source-derived |
| Reconstruction completeness | Three tables provably absent; unknown how many more |
| Regional divergence | `VER()` sites confirmed in saves and fonts; full extent unmapped |
| Count discipline | F-01 shows summary figures decay; the mitigation is mechanical derivation, applied here |

---

## 12. Carry-forward obligations by phase

| Phase | Must carry forward |
|---|---|
| **R3** — content formats | **All E4 items** (10 activities + growth tables, experience thresholds, loot tables, `tech_costs`, tile properties, font bitmaps, scene definitions). **The three absent dispatch tables** (F-07). The `VER()` regional map. |
| **R4** — engine architecture | The **five-interpreter model**. The **multiply/divide scratch asymmetry**. Six RNG consumption patterns. OD-R2-06's content/machine boundary as the rendering seam. |
| **R5** — modding | Command spaces are the extension surface: 23 battle actions, 120 screen opcodes, 16 scene commands, 7 text codes (incomplete), sound commands (partially characterized). **The absent tables also block opcode numbering.** |
| **R6** — defect disposition | **Q23**, now with new evidence: the RNG's explicit high-byte clearing proves a correct convention exists, making the poison path an **omission rather than a convention**. Plus `REQ-STATE-007A`'s withdrawal as a case study in how a plausible consequence becomes a published error. |
| **Any** | Q24 (tech effect scaling), Q33, Q34 remain statically answerable and were **not** exhausted — they were bounded, not abandoned. |

---

## 13. Disposition

### **CONDITIONAL PASS**

**Conditions:**

1. **C-01** — `PKG-TECHS` requirement prefix (F-02) corrected at the next documentation touch.
2. **C-02** — the 10 unclassified register entries (F-05) reclassified, prose preserved.
3. **C-03** — **R3 must not treat any R2 requirement as runtime-confirmed.** S4 = 0 is a standing
   property of the baseline until ROM-derived verification occurs.

**Basis for the disposition:**

- Every planned package is addressed; every remainder is named and classified into one of four
  distinct kinds.
- **Two actionable E1 activities were found and dispositioned** — VER-014 resolved, VER-011 bounded to R3. **One remains open.**
- Scope was set by owner decision against measured evidence, not assumed.
- Provenance and corpus constraints hold without exception across all 34 documents.

**Why not PASS:** **five** material findings — F-01, F-03, F-04, F-06, F-08 — **four** of them
errors I published and had to retract — one a wrong count pair, one a false behavioural claim — plus two open
documentation defects. The research is sound; its bookkeeping was not consistently so.

**Why not FAIL:** the substantive recovery is complete within the achievable evidence standard,
the errors were found and corrected rather than defended, and no compliance obligation was
breached.

---

## 14. Disposition and what is not claimed

### Owner disposition — recorded

**R2 is CLOSED with CONDITIONAL PASS**, accepted by the owner on 2026-07-29 following the bounded
closure corrections. Conditions C-01, C-02 and C-03 carry forward:

| Condition | Carried by |
|---|---|
| **C-01** — `REQ-TECH` prefix migration with supersession mappings | R3, when identifiers are next touched |
| **C-02** — the register's heterogeneous tables normalized | **discharged** during closure |
| **C-03** — no R2 requirement may be treated as runtime-confirmed | standing, through R3–R6 |

The acceptance **does not** establish original gameplay equivalence, resolve outstanding defect
dispositions, or freeze the requirements baseline.

Originally this section read "R2 is not closed. This audit recommends; the owner disposes." That
has been superseded by the owner's decision.
- **The requirements baseline is not frozen.** 343 requirements are proposed, not ratified.
- **No original-game behaviour is confirmed.** All claims are static.
- **No implementation, architecture decision, or R3 activity has begun.**