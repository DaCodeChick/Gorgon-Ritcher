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
| **S4** | Independently executed verification | Verified by execution in this project. | Authoritative. **Currently unreachable** — no ROMs (OD-R0-02), no nativeshvc (OD-R0-03). |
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
- **S4 is currently empty by circumstance, not by oversight.** OD-R0-02 forbids
  obtaining ROMs independently; OD-R0-03 excludes nativeshvc. No S4 claim exists
  and none can until the owner changes that. Any future claim promoted to S4 must
  record how it was executed.
- **S5 and S6 differ by testability.** S5 has a specified experiment; S6 does not
  yet. An S6 that later gains a specified test becomes S5.

## Register

Each entry: what is claimed, its current state, what would move it forward, and
what it blocks.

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
| **VER-011** | Per-address classification of the 53,727 aliased bytes (Q12) | S6 | S1+S2 | Yes, by systematic source analysis. Large. |
| **VER-012** | Whether RNG state persists across saves | S5 | S1 | **Re-assessed: NO.** Originally marked statically resolvable. R2 found the eight saved ranges are a *list stored in cartridge data* at `VER(0xFA7B, 0xF2AF)`, read at runtime (`src/ct/menu/save_files.c:107,145`). `STANDARD.md` §7 forbids committing ROM data, so the list is absent from the corpus. **Now blocked on ROM supply.** |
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
| **VER-036** | Determine whether any bare `BattleDivide` call site is affected by a stale `battle_product_high`. | Static analysis — **feasible** | `REQ-BFORM-013`. Does not need ROM. |

| **VER-037** | Whether upstream's native port fixed the double-÷20 evasion defect. | — | **RESOLVED by static inspection (E1).** The port removed the block deliberately: `CT@6d93df1:native/ct/src/battle/hit_chance.c:41-45` states *"as it was reckoned it comes to nothing; so it is not looked at, and the chances are those that the battles were balanced with."* Corroborated by `docs/ct/native/ORIGINAL_BUGS.md:117`, which identifies the observable fault as a leftover carry bit inflating evasion to 255. **This narrows `REQ-HIT-006`.** |
| **VER-038** | Confirm a perfect attacker misses ~1% of the time in play. | **E3** — needs execution | Arithmetic follows from `hit_chance.c:43-46`. |
| **VER-039** | ~~Confirm the level-difference bonus is always zero.~~ | **RETRACTED — premise was wrong** | The premise assumed 16-bit divisions. `BattleDivide`'s dividend is 32-bit with an uncleared upper word. An executed model shows evasion changing in 65.2% of 2^24 input triples. Superseded by VER-042. |
| **VER-042** | Trace the call order into `BattleTargetEvasion` to establish what `battle_product_high` holds in play, and therefore whether the modelled effect is observable. | **E1 — statically traceable, not done** | Highest-value open activity in PKG-HIT. Until it is done, the 65.2% figure is conditional on a clean start state that real play may not have. |
| **VER-040** | Establish the caller order of accuracy, evasion and the hit roll. | **E1** — statically traceable | Not yet done. |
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