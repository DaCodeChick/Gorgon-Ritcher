# Verification Register

A persistent register of research claims and the evidence standard each one
meets. Required by **OD-R1-07**. Supersedes the informal `PENDING VERIFICATION`
markers used in R0 and R1.

## Purpose

Static research can establish strong evidence without execution, but must not be
represented as independently verified runtime behaviour. This register makes that
distinction explicit and auditable, claim by claim, rather than as a global
disclaimer.

## The six evidence states

Per OD-R1-07. Each research claim in R2 and later carries exactly one.

| Code | State | Meaning | Sufficient to build on? |
|---|---|---|---|
| **S1** | Statically established implementation fact | Read directly from inspected source; the code says what it does. | Yes — as fact about the reconstruction |
| **S2** | Statically derived behavioural semantics | Inferred from source what the program *does* observably; not executed. | Yes — as the working specification, labelled derived |
| **S3** | Upstream-reported verification | Upstream's own equivalence/build/check results, as reported in the corpus. | Reference only. Not independent. |
| **S4** | Independently executed verification | Verified by execution in this project. | Authoritative **within the scope actually executed**. Reachable for **class E2** activities only; see §Evidence classes below. |
| **S5** | Inference requiring runtime confirmation | A specific claim that static reading cannot settle. | Not without confirmation. Each gets a required-activity entry. |
| **S6** | Unresolved behavioural question | Insufficient evidence even to state a testable claim. | No. Registered as an open question. |

### Notes on the states

- **S1 vs S2 is the critical boundary.** "The code performs `wr16(script_line_limit,
  0x0048)` at place entry" is S1. "Event scripts stop running once 72 lines have
  been displayed" is S2 — derived, and dependent on reading `$213D` as a line
  counter.
- **S3 does not upgrade anything.** Upstream's certification is evidence about
  the *reconstruction's* fidelity, produced by upstream's own tooling on hardware
  this project cannot run. It is reported, never adopted. `GR-R1-017` records
  upstream's ten self-declared limits; those limits apply to every S3 claim.
- **S4 is per-activity, not globally empty or globally blocked.** An earlier revision of
  this bullet stated that no S4 claim could exist until the owner changed OD-R0-02 or
  OD-R0-03. **That over-stated the restriction and is superseded.** `OD-R0-03A` replaced
  the blanket rule with four classes (E1–E4); **class E2 needs neither the ROM nor the
  port** and is therefore executable. It has been used: the `verification/hit_chance/`
  harnesses yield S4 **for the modelled primitives they exercised**.

  Three constraints on any S4 claim:

  1. **Scope.** An S4 result covers the primitives executed. It does **not** propagate to
     claims built on them — `PKG-HIT`'s percentages describe an enumerated input space,
     not gameplay frequency.
  2. **Eligibility is not verification.** Registering nativeshvc reclassified nothing.
     Reclassification requires performing the verification.
  3. **Neither corpus may be built or run.** E2 verification uses independently authored
     harnesses. ROM-dependent classes (E3, E4) remain blocked by `GR-R0-005`.

  Any claim promoted to S4 must record how it was executed and what it does **not** cover.
- **S5 and S6 differ by testability.** S5 has a specified experiment; S6 does not
  yet. An S6 that later gains a specified test becomes S5.

## Register

Each entry: what is claimed, its current state, what would move it forward, and
what it blocks.

### Normalised classification index

**This table is authoritative for counting.** The three detail tables below it are authoritative
for content; they use three different column layouts, which is why earlier mechanical counts of
this register were wrong.

Each activity carries **three separate structured fields** — evidence class, activity status, and
notes — so a distribution can be derived without interpreting prose. Existing substantive meaning
is preserved in the notes column.

| ID | Evidence class | Activity status | Notes |
|---|---|---|---|
| **VER-001** | **E4** | open — blocked | Upstream's byte-exact ROM rebuild (0 differing bytes, both versions). Would move S3→S4. Blocks: confidence in the whole reconstruction. |
| **VER-002** | **E4** | open — blocked | Upstream's C↔assembly equivalence, 3,825 US / 3,820 JP routines. Would move S3→S4. Blocks: all S2 semantics resting on certified C. |
| **VER-003** | **E4** | open — blocked | Sound driver equivalence (spcequiv.py, every instruction). Blocks: audio semantics. |
| **VER-004** | **E4** | partial — field scripts only | Actual extracted content: record widths, offsets, compression behaviour. Blocks: R3 format work. **Field-script slice resolved for the US candidate population (VER-044–VER-049); other domains remain open.** |
| **VER-005** | **E4** | open — blocked | Untested instruction coverage (70 US / 66 JP routines). Blocks: whether unreached code matters. |
| **VER-006** | **E4** | open — blocked | --plant false-negative rate. Blocks: how much to trust VER-002. |
| **VER-010** | **E1** | partial | Scanline gate load-bearing (Q11). Done in part — PKG-TIMING resolved it into three separable constraints; the throughput framing is answered. |
| **VER-011** | **E1** | **resolved — bounded disposition (R4)** | Per-address classification of aliased state. R4 US static disposition in [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) §§4–5: byte-accurate metric 57,977 US aliased bytes (57,981 incl. JP); saved aliases (205) classified persistent; handover/script-whitelisted state mapped; remaining non-saved aliases dispositioned as context-dependent storage reuse or unresolved alias behavior (not proven incidental scratch). No native field per address. |
| **VER-012** | **E4** | **resolved — US static scope (R4)** | Whether RNG state persists across saves. US ROM save-block list at `$FF:FA7B` inspected in R4: only `draw_place_between_battles` (`$7E:29AD`) is saved; field/scene/active-battle indices are not. JP/runtime save equivalence remains unverified. See [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) §§5, 12. |
| **VER-013** | **E1** | partial | Whether conditional RNG consumption shifts later draws. PKG-RNG establishes the rules and four field consumers; battle consumers enumerated in part. |
| **VER-014** | **E1** | **resolved, with a bounded remainder** | **824 lines / 873 occurrences** of `VER()`. **725 address-shaped**, **108 small-constant** (a changed *value*, not a changed location), **40 unclassified** (non-numeric operands; 29 are bare `VER(SYM, SYM)` needing name resolution). By file count: menu 39, scene 18, world 9, btlgfx 8, battle 5, include 4, system 3, field 2, sound 1. **The 108 are the significant ones**: item-name bytes, letters-per-call, visible entries, row steps, tile counts. **Correction:** an earlier entry reported "824 sites" beside "725 + 108" — different units, lines versus occurrences. The denominator is **873**, and 40 sites remain unexamined. |
| **VER-015** | **E1** | partial | Whether voice/sound contention is observable (Q13). Partly — upstream removed one instance. |
| **VER-016** | **E4** | open — blocked | Battle action/effect script format (Q14). CORRECTED: this entry previously named tbl_C17A6B and tbl_C1B88D as the method, but PKG-BSCRIPT established neither has a C counterpart. Not statically resolvable. |
| **VER-020** | **E4** | resolved — US only | Whether the field table (C0FE00) and battle table (FDBA61) hold the same 256-byte permutation. **RESOLVED (E4): byte-identical 256-byte permutations in the US ROM; one table suffices for US.** JP unexamined. |
| **VER-021** | **E3** | open — blocked | Party idle-draw cadence against observed behaviour. No current host-side observer. Structure is S1; in-play rhythm is S5. |
| **VER-022** | **E4** | open — blocked | Whether the demonstration battle is reachable in normal play. Forces all draws to the low bound. REQ-RNG-014. |
| **VER-023** | **E4** | open — blocked | Range and distribution of object_script_delay. Per-object values are content data, not code. Limits claim scope. |
| **VER-024** | **E4** | open — blocked | Whether any place overrides script_commands_a_turn from its default of 5. Default verified in code (place_setup.c:294); overrides are content. |
| **VER-025** | **E3** | open — blocked | Whether a script turn can actually be truncated by the frame deadline in play. The bound is S1 in code; whether the branch is ever taken is unknown. |
| **VER-026** | **E3** | open — blocked | Whether the cut-off-wait restart path is reachable in practice. wait_turns handles it deliberately; reachability unknown. |
| **VER-027** | **E4** | partial — US candidate population only | Whether script position 0 is ever a valid function start, which would collide with the sentinel. REQ-EVENT-006. **US: no zero entry in 122,352 entries across 488 candidate scripts (E4).** Own scripts and skipped blocks unexamined. |
| **VER-028** | **E4** | partial — US candidate population only | Which of the 224 implemented command IDs shipped scripts actually use. Separates dead handlers from merely-unreferenced ones. **US: 220 of 224 statically reachable; $3B, $3C, $5D, $7B never reached (E4).** JP and own scripts unexamined. |
| **VER-029** | **E4** | partial — US candidate population only | Whether the 16-function and 64-object bounds are approached in real content. Design limits or address-arithmetic artifacts. **US: 16 functions/object is structural; object count reaches exactly 64 (E4).** JP unexamined. |
| **VER-044** | **E4** | resolved — US only | Field-event dispatch table `EventCommand` (256 entries, 225 distinct handlers, 32 unused) verified entry-by-entry against the US ROM. JP inferred from shared `%at` directives only. See `R3-DISPATCH-TABLES.md`. |
| **VER-045** | **E4** | resolved — US only | Screen-presentation dispatch `BattleGfxScreenOpcode` (122 entries) and scene dispatch `SceneScriptCommands` (16) verified against the US ROM. |
| **VER-046** | **E4** | resolved — US candidate population only | All 443 `$B8` dialogue-list references resolve to one of the 26 listed addresses; all 4,475 dialogue entries terminate; 0 show/ask text numbers exceed their list count. |
| **VER-047** | **E4** | resolved — US candidate population only | All 1,585 `$48`–`$4E` memory operands classify into the 34 converter memory places; all 34 used. Validates the whitelist against shipped data, not the handlers' runtime behaviour. |
| **VER-048** | **E4** | resolved — US candidate population only | Compression behaviour for field scripts: 488/488 candidates decompress, ≤2 parts, one boundary mode. Domain-specific; does not generalise. |
| **VER-049** | **E4** | partial — US only | Whether the 17 non-candidate script pointers hold valid packed blocks. 16 fail decompression; index 24 decompresses but is referenced only by place records 496–511. Skipped blocks (231–235, 320–322) are used by place records but fail decompression as packed blocks. |
| **VER-030** | **E3** | open — blocked | Whether the equal-level discarded-call behaviour is observable in play. A same-level call is silently dropped (REQ-EVENT-007). |
| **VER-031** | **n/a** | open — unresolvable | Whether enter_level's countdown reset is intentional or an artifact of a shared helper. SOURCE SILENCE — no evidence class can settle upstream intent. The effect is real either way (REQ-EVENT-022). |
| **VER-032** | **E4** | open — blocked | Whether any shipped attack uses kind 9 or 10, making the dispatch defect observable. REQ-BFORM-003. |
| **VER-033** | **E4** | open — blocked | Maximum attacker stat, and whether strength/3 + 1 can reach 255. Would hit the width-255 non-advancing RNG case. |
| **VER-034** | **E3** | open — blocked | Whether the divide-then-multiply truncation is observable. REQ-BFORM-008. Computed numerically from source; not observed. |
| **VER-035** | **E3** | open — blocked | Whether the random damage extra is added undiminished by target resistance. REQ-BFORM-011. Easy to get wrong. |
| **VER-036** | **E1/E3** | partial | Whether any bare BattleDivide call site is affected by a stale battle_product_high. 14 sites enumerated; safe exactly when the preceding product is below 65536. scale_figure provably safe. Remainder needs runtime operand magnitudes. |
| **VER-037** | **E1** | resolved | Whether upstream's native port fixed the double-div-20 evasion defect. RESOLVED by static inspection: the port removed it. |
| **VER-038** | **E3** | open — blocked | Whether a perfect attacker misses ~1% of the time in play. Arithmetic follows from hit_chance.c:43-46. |
| **VER-039** | **n/a** | retracted | Whether the level-difference bonus is always zero. RETRACTED — premise assumed 16-bit divisions; BattleDivide's dividend is 32-bit. |
| **VER-040** | **E1** | resolved | Caller order of accuracy, evasion and the hit roll. RESOLVED: strike() order established; REQ-HIT-012 confirmed. |
| **VER-041** | **E4** | open — blocked | Whether helpful-state bit 0x01 is ever set by content. Decides whether the port's dropped x2 evasion branch was inert. |
| **VER-042** | **E1** | resolved | What battle_product_high holds in play for BattleTargetEvasion. RESOLVED: the modelled effect does not arise — every branch multiplies first and the product is below 65536. |
| **VER-043** | **E1/E3** | partial | Which battle callers leave battle_product_high dirty. BattleTimerPoison confirmed. Remainder needs runtime state. |

| Evidence class | Count | | Activity status | Count |
|---|---|---|---|---:|
| E4 — ROM content/supply | 18 | | open | 27 |
| E1 — statically resolvable | 8 | | partial | 5 |
| E3 — needs execution | 7 | | resolved | 4 |
| E1/E3 — partial, remainder E3 | 2 | | retracted | 1 |
| n/a — unresolvable or retracted | 2 | | | |

**37 activities.** Counted by parse of the normalized table, not by hand.

**Derived distribution — 37 activities, counted by parse:**

| Evidence class | Count | | Activity status | Count |
|---|---:|---|---|---:|
| E4 — ROM content/supply | 18 | | open | 25 |
| E1 — statically resolvable | 8 | | partial | 5 |
| E3 — needs execution | 7 | | resolved | 6 |
| E1/E3 — partial, remainder E3 | 2 | | retracted | 1 |
| n/a — unresolvable or retracted | 2 | | | |

**R4 addendum (qualified during owner review):** VER-011 remains resolved as a bounded state-ownership disposition, but unsaved aliases are **not** classified as proven incidental scratch: persistence and semantic importance are independent, so transient semantic state is retained and remaining aliases are context-dependent storage reuse or unresolved alias behavior. VER-011 and VER-012 moved to resolved (VER-012 US static scope), so the counts above are restated from open 27/resolved 4 to open 25/resolved 6. The R3-era statement that VER-011 was the one open E1 activity is historical; see the R4 resolution section at the end. An earlier R3 report stated zero actionable E1 activities; that came from a parse that could not read an evidence class out of a heterogeneous table, and was wrong.

### Currently blocked on ROM supply

| ID | Claim / activity | Now | Would become | Blocked by | Blocks |
|---|---|---|---|---|---|
| **VER-001** | Upstream's byte-exact ROM rebuild (0 differing bytes, both versions) | S3 | S4 | ROMs | Confidence in the whole reconstruction |
| **VER-002** | Upstream's C↔assembly equivalence, 3,825 US / 3,820 JP routines | S3 | S4 | ROMs | All S2 semantics resting on certified C |
| **VER-003** | Sound driver equivalence (`spcequiv.py`, every instruction) | S3 | S4 | ROMs | Audio semantics |
| **VER-004** | Actual extracted content: record widths, offsets, compression behaviour | S3 | S4 | ROMs | R3 format work |
| **VER-005** | Untested instruction coverage (70 US / 66 JP routines) | S3 | S4 | ROMs | Whether unreached code matters |
| **VER-006** | `--plant` false-negative rate | S3 | S4 | ROMs | How much to trust VER-002 |

### Statically resolvable, not yet resolved

| ID | Claim / activity | Now | Would become | Method available? |
|---|---|---|---|---|
| **VER-010** | Whether the scanline gate is load-bearing (Q11) | S5 | S2/S6 | **Done in part** — see `packages/PKG-TIMING.md`. The question was resolved into three separable constraints; the throughput framing is answered. REQ-TIMING-012 remains S6. |
| **VER-011** | Per-address classification of the 53,727 aliased bytes (Q12) | **resolved in R4** | S1+S2 (bounded disposition) | US static state-ownership analysis; see [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) §§4–5. Historical R3 row retained; metric corrected to byte-accurate 57,977 US aliases. |
| **VER-012** | Whether RNG state persists across saves | **resolved in R4 (US static)** | S1 / E4 | US ROM save list inspected read-only: `draw_place_between_battles` (`$7E:29AD`) saved; field `$7E:01F8`, scene indices and active battle draw indices not saved. JP/runtime equivalence remains unverified. |
| **VER-013** | Whether conditional RNG consumption shifts later draws | S5 | S2 | **Done in part** — `packages/PKG-RNG.md` establishes the consumption rules and four field consumers (closed list). Battle consumers are enumerated by count only; PKG-BFORM/PKG-EAI must finish. |
| **VER-014** | US vs JP behavioural differences per subsystem (Q15) | S6 | S1+S2 | Yes — `VER()` sites and `config/ct/ram/jp.csv`. |
| **VER-015** | Whether voice/sound contention is observable (Q13) | S5 | S2/S6 | Partly — upstream removed one instance. |
| **VER-016** | Battle action/effect script format (Q14) | S6 | S1+S2 | Yes — `tbl_C17A6B`, `tbl_C1B88D`. |

### Registered during R2

| ID | Activity | Blocked by | Notes |
|---|---|---|---|
| **VER-020** | Establish whether the field table (`C0FE00`) and battle table (`FDBA61`) hold the same 256-byte permutation. | **ROM supply** | Determines whether one table suffices or two are needed. `REQ-RNG-013`. |
| **VER-021** | Confirm the party idle-draw cadence against observed behaviour. | No current host-side observer | Structure is S1; in-play rhythm is S5. |
| **VER-022** | Determine whether the demonstration battle is reachable in normal play. | ROM supply or observation | Forces all draws to the low bound. `REQ-RNG-014`. |
| **VER-023** | Determine the range and distribution of `object_script_delay` across real objects. | **ROM content** | Per-object values are content data, not code. Limits claims about event cadence as experienced. |
| **VER-024** | Determine whether any place overrides `script_commands_a_turn` from its default of 5. | **ROM content** | Default verified in code (`place_setup.c:294`); overrides are place-specific. |
| **VER-025** | Confirm a script turn can actually be truncated by the frame deadline in play. | Runtime observation | The bound is S1 in code; whether the branch is ever taken is not. |
| **VER-026** | Confirm the cut-off-wait restart path is reachable in practice. | Runtime observation | `wait_turns` handles it deliberately; reachability unknown. |

| **VER-027** | Determine whether script position 0 is ever a valid function start, which would collide with the empty-slot sentinel. | **ROM content** | `REQ-EVENT-006`. Sentinel/value ambiguity; original appears to rely on it never arising. |
| **VER-028** | Determine which of the 226 documented command IDs shipped scripts actually use. | **ROM content** | Separates dead handlers from merely-unreferenced ones. |
| **VER-029** | Determine whether the 16-function and 64-object bounds are approached in real content. | **ROM content** | Whether they are design limits or address-arithmetic artifacts. |
| **VER-030** | Confirm the equal-level discarded-call behaviour is observable in play. | Runtime observation | A same-level call is silently dropped (`REQ-EVENT-007`). No modern analogue. |
| **VER-031** | Determine whether `enter_level`'s countdown reset is intentional or an artifact of a shared helper. | Source silence | Its effect is real either way (`REQ-EVENT-022`); upstream intent unknown. |

| **VER-032** | Determine whether any shipped attack uses kind 9 or 10, making the dispatch defect observable. | **ROM content** | `REQ-BFORM-003`. Upstream documents kinds 9/10 as dead code. If content uses them, preserving the defect changes battle outcomes. |
| **VER-033** | Determine the maximum attacker stat and whether `strength/3 + 1` can reach 255. | **ROM content** | Would hit the width-255 non-advancing RNG case from `PKG-RNG`. |
| **VER-034** | Confirm the divide-then-multiply truncation is observable — a power buff leaving low damage unchanged or zeroing it. | Runtime observation | `REQ-BFORM-008`. Computed numerically from source; not observed in play. |
| **VER-035** | Confirm the random damage extra is added undiminished by target resistance. | Runtime observation | `REQ-BFORM-011`. Easy to get wrong. |
| **VER-036** | Determine whether any bare `BattleDivide` call site is affected by a stale `battle_product_high`. | **PARTIALLY RESOLVED — remainder E3** | **14 bare call sites** enumerated. **`BattleMultiply` clears `battle_product_high` unconditionally at entry; `BattleDivide` never clears or restores it** — it consumes it as the 32-bit dividend's upper word. So a site is safe exactly when the preceding multiply's product is below 65536. `scale_figure` is **provably safe** (≤255×10=2550). `BattleTargetEvasion`'s `0x40` branch multiplies but does not divide. **For the remainder, safety depends on runtime operand magnitudes — not statically determinable.** See VER-043. `REQ-BFORM-013`. |

| **VER-037** | Whether upstream's native port fixed the double-÷20 evasion defect. | — | **RESOLVED by static inspection (E1).** The port removed the block deliberately: `CT@6d93df1:native/ct/src/battle/hit_chance.c:41-45` states *"as it was reckoned it comes to nothing; so it is not looked at, and the chances are those that the battles were balanced with."* Corroborated by `docs/ct/native/ORIGINAL_BUGS.md:117`, which identifies the observable fault as a leftover carry bit inflating evasion to 255. **This narrows `REQ-HIT-006`.** |
| **VER-038** | Confirm a perfect attacker misses ~1% of the time in play. | **E3** — needs execution | Arithmetic follows from `hit_chance.c:43-46`. |
| **VER-039** | ~~Confirm the level-difference bonus is always zero.~~ | **RETRACTED — premise was wrong** | The premise assumed 16-bit divisions. `BattleDivide`'s dividend is 32-bit with an uncleared upper word. An executed model shows evasion changing in 65.2% of 2^24 input triples. Superseded by VER-042. |
| **VER-042** | Trace the call order into `BattleTargetEvasion` to establish what `battle_product_high` holds in play. | **RESOLVED (E1) — the modelled effect does not arise** | **`strike()` order established (VER-040):** fetch kind figures → fetch hit figures → attacker accuracy → target evasion → **hit roll** → fetch strength figures → attack strength → defence → damage. **Every branch of `BattleTargetEvasion` performs a `multiply` first, and `BattleMultiply` clears `battle_product_high` unconditionally at entry.** In `scale_figure` the product is at most 255×10 = 2550, below 65536, so the high word is **0**. **No dirty upper word reaches any divide on this path.** The earlier modelled effect is therefore **not observable in the evasion computation**. |
| **VER-043** | Determine whether any *battle* caller leaves `battle_product_high` dirty across a divide, and if so which. | **PARTIALLY RESOLVED (E1); remainder is E3** | **Confirmed instance: `BattleTimerPoison`.** It sets the divisor's low byte only and never writes `battle_product_high`, so its divide has **two potentially stale words**. **Whether either is nonzero at runtime is not statically determinable** — it depends on what ran earlier in the frame. That remainder is **E3** (needs execution) and stays blocked. |
| **VER-040** | Establish the caller order of accuracy, evasion and the hit roll. | **RESOLVED (E1)** | `attack_kinds.c:167-186`, `strike()`. Order: **kind figures → hit figures → attacker accuracy → target evasion → hit roll → strength figures → attack strength → defence → damage.** Confirms REQ-HIT-012: the hit roll precedes the strength draw, so a missed attack consumes one draw. **Also: `BattleTargetEvasion`'s return value is discarded** — it communicates through globals, not its result. Attack flag `0x20` skips the whole hit phase, making the attack auto-hit. |
| **VER-041** | Determine whether helpful-state bit `0x01` is ever set by content. | **E4** — ROM content | Decides whether the port's dropped ×2 evasion branch was inert. Original timers only clear `0x80`/`0x40`. |

## Eligibility is assessed per activity (OD-R0-03A)

The register previously carried a **blanket** prohibition: no claim could reach S4
while OD-R0-02 and OD-R0-03 stood. That blanket rule is replaced by **per-activity
assessment**, per the owner's R2 supplement. nativeshvc is now registered as
`NSHVC@9f26b1e` — see [R0S-nativeshvc-registration.md](R0S-nativeshvc-registration.md).

Four eligibility classes, assessed **per activity**:

| Class | Meaning | Current members |
|---|---|---|
| **E1 — statically resolvable now** | Answerable by source inspection alone | VER-013 (battle half), VER-036, and the remainder of the packages |
| **E2 — executable without ROM or port** | A documented, ROM-free test may qualify as S4 | none scheduled yet |
| **E3 — needs execution** | Requires building a reference repository | **still blocked** — the owner forbade building or running either repository |
| **E4 — needs ROM images** | Values live in cartridge data | VER-001…004, 012, 020, 023, 024, 027, 028, 029, 032, 033 |

**Rules that survive the amendment:**

- Eligibility is **not** verification. Nothing above reclassifies a claim.
- **nativeshvc's availability verifies no behavioural claim.** It is comparative
  material, and it contains no game data.
- An **E2** test may qualify as S4 only with documented methodology, scope and
  limitations — and only if it requires neither ROM images nor the native port.
- **E3 remains blocked.** Registering the corpus did not authorize execution.
- nativeshvc has **no authority on original game behaviour**. It answers "what does
  the engine do", never "what does Chrono Trigger do".

**Net effect today: none.** No activity changed class except that the prohibition is
now assessed individually rather than globally. VER-016 moves from "unreachable" to
"partly statically approachable", because `native/ct` is in the *primary* corpus and
nativeshvc supplies the engine's state contract; the full answer still needs
execution (E3).

### A correction worth stating plainly

**VER-012 was assessed wrong in the R1 closure.** It was marked "Yes — inspect
save/restore routines", statically resolvable. R2 inspected them and found the
save writes eight work-RAM blocks whose ranges come from a **list in cartridge
data**, read at runtime. The routines are fully readable; the *answer* is not in
them. This is a case where reading more source would not have helped, and it is
recorded rather than quietly re-scored, because a register that only ever moves in
one direction is not a control.

### Root cause shared by several blockers

VER-001…004, VER-012, VER-020, VER-023 and VER-024 all reduce to one cause: **the
needed values are cartridge data, and corpus `STANDARD.md` §7 forbids committing
ROM data.** They are genuine blockers under OD-R0-02, not research gaps, and are
reported as such rather than estimated around.

### Policy constraints on this register

- **Do not promote a claim to S4** without recording the execution method. *(Amended
  by OD-R0-03A — see the next section. The requirement to record the method stands.)*
- **Do not report S2 as S4** in any phase document or owner summary.
- **Upstream-reported results are always S3**, never S4, regardless of how
  rigorous upstream's method is.
- **S6 entries must be registered as open questions** with a phase assignment,
  not silently dropped.
- **Every S5 entry needs a specified future activity**, recorded here, so that a
  future verification pass is actionable rather than exploratory.

## Relationship to other registers

| Register | Holds | Location |
|---|---|---|
| This register | Evidence state per claim; future verification activities | `docs/research/VERIFICATION-REGISTER.md` |
| Blocker register | External dependencies and standing conditions | R0 §8 |
| Question register | Open research questions | R1 Part II; updated per phase |
| Coverage matrix | Subsystem research depth | R1 §9; updated per phase |
| Requirements traceability | Behavioural requirements and their evidence | R2 onward |

A single claim may appear in several registers; the evidence state here governs
how it may be described elsewhere.
---

## Provenance remediation record

Recorded so the correction history stays visible rather than being silently repaired.

### Reproduced source text removed from R2 packages

An independent review found that R2 research packages quoted **verbatim reconstructed
upstream C**. Measurement across `docs/research/`:

| Measure | Before | After |
|---|---:|---:|
| Fenced `c` blocks in R2 packages | 45 | **0** |
| Substantive quoted lines found byte-identical in `src/ct/` | 95 of 168 (56.5%) | **0** |

**Twelve packages were affected**, not one: PKG-ASTR, PKG-BFORM, PKG-BARRIER, PKG-HEAL,
PKG-HIT, PKG-LEVEL, PKG-PROG, PKG-RNG, PKG-SPOILS, PKG-STATE, PKG-TECHS, PKG-TIMING, plus
`CROSS-SUBSYSTEM.md` and `R2-semantic-recovery.md`. `R0S-nativeshvc-registration.md` also
carried three lines from nativeshvc and one build line from the corpus; those are
restated as description.

Every quotation was replaced by an **independently authored** semantic description,
mathematical expression, or precise citation. **No behavioural claim was withdrawn** —
each was restated, and the citations remain so a reader can check it against the corpus.

The removal follows **OD-R0-04**: reconstructed game code is studied, never copied. The
policy was not new; its application to *research prose* had not been enforced. That gap is
the actual defect, and it is wider than the one file the review named.

### Owner disposition requested — previously published revisions

**This is reported, not corrected by me.** The affected text was committed and, per the
unexplained remote synchronisation recorded in `README.md`, may already be published.
Remediating published history would require a rewrite or force-push, both of which are
outside authorization.

**Action requested:** decide whether already-published revisions need separate handling,
or whether the corrected commits are sufficient going forward.

### Documents deliberately NOT rewritten

| Document | Why |
|---|---|
| `R1-reference-architecture-audit.md` | **Closed and accepted.** Carries 16 corpus-verbatim lines. Reported here rather than edited, because altering an accepted deliverable is an owner decision. |
| `R0-corpus-inventory.md` | Closed. Its `GR-R0-006` text is **annotated** with the `OD-R0-03A` amendment rather than replaced, preserving the record as written. |

### What was reconciled

| Item | Was | Now |
|---|---|---|
| S4 reachability | "currently unreachable", stated globally | **Per-activity.** Class E2 is executable; scope and eligibility limits recorded |
| nativeshvc | "absent" | **Available, registered `NSHVC@9f26b1e`, research access only**; `OD-R0-03` stands verbatim |
| Corpus pin | `6d93df1` presented as the pin, working tree as ahead | **Two load-bearing revisions**: `6d93df1` historical, `f7e8a6a` active baseline |
| Native-port drift | "Native-port code (`native/ct/**`) is also unchanged" | **Wrong.** 21 files changed there, 18 under `native/ct/src/`. The delta audit was right; the README was not. |

### Revisions carrying reproduced corpus text — for separate owner disposition

Recorded, not remediated. **No history is rewritten, no branch deleted, nothing pushed.**

The reproduced text entered at the commits that introduced the affected packages. Every
revision from the first package commit onward carries at least some of it, and the material
is present in published history.

| First appearance | Package or document | Text |
|---|---|---|
| Package commits R2 | All twelve R2 packages, `CROSS-SUBSYSTEM.md`, `R2-semantic-recovery.md` | Quoted reconstructed C, up to 95 lines in aggregate |
| `R1-reference-architecture-audit.md` commits | R1 audit | 16 lines, **now amended** under the owner's closed-document authorization |
| `R0S-nativeshvc-registration.md` | nativeshvc registration | 3 nativeshvc lines and 1 corpus build line, **now amended** |

**Disposition options, none taken by the research:**

1. Accept the exposure — the corrected commits are authoritative going forward.
2. Squash or re-author the affected commits, which rewrites published history.
3. Treat the repository as provisional and re-publish from a clean history.

**Option 2 and 3 are outside the research agent's authorization and are not recommended
without the owner's explicit decision.** This record exists so the decision can be made on
facts rather than reconstruction.

**Commit messages were checked separately:** 617 message lines across the repository's
history were compared against the corpus. **Zero verbatim matches.** The exposure is in
committed documents only, not in message text.

### Going forward — OD-R0-04 scope

The owner directed that OD-R0-04 be enforced across **all future research deliverables**,
specifically including:

- research documentation and package write-ups;
- **verification artifacts** — harness sources must be independently authored, which they
  already are; `verification/` quotes corpus text only in citation comments naming a file
  and line, never reproduced statements;
- **commit messages**.

The failure mode was not a rule anyone broke deliberately. It was an unexamined assumption
that "quoting a few lines to make a point" was analysis rather than reproduction. It is
both, and the second is not permitted.

### Verification artifacts — sweep result and assessment

A whole-repository sweep compared **5,137 substantive lines** of documentation and
verification source against the corpus. **Four matched**, all in the hit-chance harnesses:

| Line | Match | Assessment |
|---|---|---|
| `model.c:14`, `magnitude.c:1` | `#include <stdbool.h>` | Standard library header. Not corpus-specific. |
| `model.c:19` | `typedef uint16_t u16;` | Conventional type alias. The corpus's `machine.h:17` happens to use the same spelling. |
| `model.c:20` | `typedef uint32_t u32;` | Same. |

**Assessed as not substantive reproduction.** None contains logic, an algorithm, a formula,
or a behavioural statement. The match is on C boilerplate and on naming convention shared by
the 65816 decompilation community, not on upstream expression.

**The distinction being applied:** OD-R0-04 forbids reproducing upstream's *work*. A header
include and a type alias are not work. The harnesses' arithmetic — the division loop, the
scaling chain, the magnitude model — is independently authored from the specification, and
none of it matches the corpus line-for-line.

**This is an assessment, not a waiver.** If the owner reads the policy more strictly, the
fix is trivial: rename the aliases. It is recorded rather than silently accepted.

## Reconciliation — US ROM supplemental registration (R3)

The supplemental US ROM registration (SHA-1
`de5822f4f2f7a55acb8926d4c0eaa63d5d989312`) moved **E4 ROM-content**
claims only. It does not move any S4 runtime claim, does not settle
JP-only questions, and does not reopen closed phases.

| ID | Before | After | Basis |
|---|---|---|---|
| VER-027 | open — blocked | partial (US candidate population) | 0 zero entries in 122,352 |
| VER-028 | open — blocked | partial (US candidate population) | 220 of 224 implemented statically reachable |
| VER-029 | open — blocked | partial (US candidate population) | object count reaches exactly 64 |
| VER-044–VER-049 | (new) | resolved / partial as recorded above | `verification/rom/`, `R3-DISPATCH-TABLES.md`, `packages/PKG-CEVT.md` §10 |

**Not moved by R3:** VER-001–VER-006 (upstream equivalence requires building/running the corpus),
VER-012 (save-data list is ROM content, but save inspection was not performed in R3), VER-020,
VER-022–VER-026, VER-030–VER-035, VER-038, VER-041 (runtime or JP-only). E4 evidence about
data shape is not S4 evidence about execution; the two must not be conflated in future
entries.

The distribution counts in the normalised index predate this
reconciliation and are not restated here; the index rows themselves
are the authoritative record.

## Reconciliation — R4 architecture carry-forward resolution

R4 resolved or dispositioned the statically recoverable carry-forwards using the
US ROM and pinned source. This section supersedes the R3-era status text for
VER-011 and VER-012 only; all other entries remain as recorded. Full evidence,
counts, boundaries and blocked remainders are in
[R4-carry-forward-resolution.md](R4-carry-forward-resolution.md).

| ID | R4 status | Basis | Remainder / blocked boundary |
|---|---|---|---|
| VER-011 | Resolved — bounded state-ownership disposition | US state CSV byte-accurate expansion + save blocks + script memory-operand classification (1,585 sites, 34 places, 3,117 whitelist bytes). 57,977 US aliased bytes (57,981 incl. JP); 205 saved aliases; 1,807 aliased whitelist bytes; 3,109 whitelist bytes with CSV rows. R1 figure 53,727 of 88,718 reproduced only by count-only expansion excluding JP (methodology correction). | No per-address proof; non-saved aliases dispositioned as context-dependent storage reuse or unresolved alias behavior (not proven incidental scratch); JP parity not claimed. |
| VER-012 | Resolved — US static scope | US ROM save list `$FF:FA7B` decoded (8 ranges, 2,100 bytes). Only RNG field saved is `draw_place_between_battles` (`$7E:29AD`); field index `$7E:01F8`, scene indices, active battle indices not saved; field seed source play-time frames (`$7E:0400`) saved. | JP/runtime save equivalence unverified. |
| VER-020 | Closed (unchanged) | R3 US field/battle 256-byte permutation identity. | Not outstanding; no new claim. |

**R4 carry-forward result:** VER-011 and VER-012 no longer count as outstanding
in the R3 carry-forward register. R3 rows CEVT-CF-01/03/04/05/08, CBTL-CF-01 and
CART-CF-01 are resolved for US static scope; CIN-CF-01 and CFIELD-CF-01 remain
partial with explicit blocked remainders; CEVT-CF-06/07/09, CAUD-CF-01,
VER-001…006 and runtime verification rows remain blocked/dispositioned exactly
as in [R3-CARRY-FORWARD.md](R3-CARRY-FORWARD.md) and the R4 carry-forward record.

**Evidence limit.** R4 results are S1/S2 source-derived semantics and E4 static
ROM content. They are not S4 runtime verification and do not change the R3
CONDITIONAL PASS disposition.

## Reconciliation — R5 modding, extensibility and content authoring research

R5 is research and architectural planning only. It adds no ROM-backed
measurement and executes no original game, upstream converter or corpus, so no
verification row is newly resolved, reclassified or upgraded. The R3/R4
blocked, partial and dispositioned rows remain unchanged, including VER-001–006,
VER-011/012, VER-020 and runtime/JP rows. R5 inspected both reference corpora
read-only and found both clean at the active pins (`CT@21d4d3d`, `NSHVC@4bd88999`):
no corpus advanced and no delta audit was needed. R5 requirements, proposed ADRs,
scenarios and residual risks are recorded in [R5-research.md](R5-research.md),
[R5-ADR-register.md](R5-ADR-register.md) and [R5-closure-audit.md](R5-closure-audit.md).
R5 evidence is derived project-level research; there is no S4 upgrade and no
original-game equivalence claim. Future modding verification seams
(ADR-R5-016 / ADR-R4-014) remain conceptual, and independently observed runtime
evidence remains blocked.

## Reconciliation — R6 final architectural reconciliation

R6 is research consolidation, requirements engineering, architectural
reconciliation and bounded tooling only. It adds no ROM-backed measurement and
executes no original game, upstream converter or reference corpus, so no
verification row is newly resolved, reclassified or upgraded. All S1–S6 evidence
states, E1–E4 activity classes, VER-001–VER-049 entries and R3/R4 carry-forward
classifications remain as recorded. R6 confirmed both reference corpora clean at
the active pins (`CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7`,
`NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d`): neither advanced, so no delta
audit or corpus sync was needed.

R6 consolidates the outstanding obligations into `E-R6-01`–`E-R6-15` in
[R6-evidence-obligations.md](R6-evidence-obligations.md). They preserve the
existing evidence boundaries: static analysis and synthetic fixtures do not
establish original-game equivalence; JP evidence, original execution, original
captures, upstream converter/corpus execution and original-save import remain
blocked or optional/deferred as previously recorded. Fidelity obligations
constrain specific profile/release claims, not foundational engine work.
`GR-REQ-BASELINE-01` was accepted and frozen on 2027-01-01 from candidate
revision `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2` under owner authorization
(see [R6-baseline-freeze.md](R6-baseline-freeze.md)); the bounded final review
did not change any evidence classification, S1–S6/E1–E4 state, VER entry or
E-R6 obligation. R6 tooling validates record structure and traceability, not
runtime fidelity or semantic truth.
