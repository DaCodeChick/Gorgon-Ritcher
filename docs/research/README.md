# Gorgon Ritcher — Research Documentation

Research record for the Gorgon Ritcher engine project. This directory holds durable
findings; it holds no engine code and no implementation scaffolding.

## Scope of this directory

Research only. Findings, evidence references, dispositions, and open questions.
Architecture proposals and owner decision requests are recorded here and are not
authorisation to implement.

## Reference corpus notation

Findings that cite the upstream decompilation use this notation:

```
CT@6d93df1:src/ct/field/battle_handover.c:31-46
└─┬──────┘ └──────────────┬──────────────┘└────┬─────┘
  corpus           repository-relative      line range
                   path within the corpus
```

`CT` denotes the local read-only checkout described in
[R0 corpus inventory](R0-corpus-inventory.md). **Two revisions are load-bearing:**

| Revision | Tag | Role |
|---|---|---|
| `6d93df1` | `v1.3` | the **historical citation pin**. Every finding recorded before the R2 baseline move cites it. |
| `f7e8a6a` | `v1.4` | R2/R3 citation pin, adopted after a bounded delta audit. |
| `21d4d3d` | `v1.5` (tag at parent `70c6290`) | the **authorized active research baseline** as of R4, adopted after a bounded delta audit. |

All repository-relative paths resolve against the commit **stated in the citation**.
A `6d93df1` or `f7e8a6a` citation must be resolved against that commit, **not** the working tree.

**The move was made externally, not by the research.** An `git pull --ff` advanced the
working checkout during R2; the reflog records
`pull --ff --recurse-submodules --progress -- origin: Fast-forward`. Owner acceptance
followed.

Verified at the time of the move: **every source file cited in R2 is byte-identical
between the two revisions.** The only changed file among those cited is
`docs/ct/native/ORIGINAL_BUGS.md` (1 line), and the specific line cited (`:117`) is
identical at both. **No R2 citation is invalidated by the drift.**

**The delta was audited and the new revision adopted.** See
[corpus delta audit](CORPUS-DELTA-6d93df1-f7e8a6a.md). 29 files changed:

| Area | Files |
|---|---:|
| `native/ct/**` — the upstream native port | 21 |
| `docs/ct/**` — documentation | 6 |
| `release/**` | 2 |

**Unchanged:** `src/ct/**` (the certified C reconstruction), `asm/ct/**` (verified
assembly), `config/ct/**` (ROM/RAM/dispatch definitions), and `tools/ct/**`,
`tools/common/**` (conversion tooling). **Every existing finding cites one of the
unchanged areas, so none is affected.**

**Correction.** An earlier revision of this README stated that native-port code
(`native/ct/**`) was unchanged. **That was wrong** and contradicted the delta audit,
which records 21 changed files there — 18 of them under `native/ct/src/`, including the
new cinematics path (`movie_neural.h/.m`) and touch-input work. The audit was right; the
README was not. Corrected here. **`native/ct/**` remains comparative evidence only**
(evidence class 4) and has no bearing on original game behaviour.

**Citation policy:** new findings cite `CT@21d4d3d`; existing findings **keep** the
revision they cite and remain accurate. Commit identifiers were not mechanically
replaced. Every named revision is load-bearing — a citation resolves against its
stated commit, not the working tree.

**A corpus update is not adopted by moving the baseline.** It requires a bounded delta
audit establishing what changed, what did not, and whether unchanged code is
re-interpreted by changed callers.

`NSHVC` denotes the supplemental read-only checkout registered in
[R0S nativeshvc registration](R0S-nativeshvc-registration.md). Its active comparative
pin is `4bd88999` (API 6.43.1), adopted after a bounded delta audit; historical
`NSHVC@9f26b1e` (6.41.4) citations are preserved as written. It is engine research
material only: not a build, runtime, or architectural dependency, and **not authority
on the original game's behaviour**.

Both corpora are read-only. Research never modifies either, checks out other
revisions, copies contents into this repository, or builds or executes either.
R5 inspected both read-only on 2026-12-31 and R6 confirmed them clean on
2027-01-01 at the active pins (`CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7`,
`NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d`); no advance and no delta audit
was needed.

## Finding identifiers

```
GR-<PHASE>-<NNN>
```

Examples: `GR-R0-012`, `GR-R2-003`. Identifiers are stable and are never reused
after a phase closes. A finding that is later contradicted keeps its identifier
and gains a superseding note; it is not deleted.

## Classification

Every finding carries exactly one primary classification:

| Label | Meaning |
|---|---|
| `ESTABLISHED` | Confirmed by direct inspection or reproducible execution. |
| `SOURCE-DERIVED` | Read directly from an inspected source or document; not independently confirmed. |
| `INFERRED` | Reasoned from evidence; not directly demonstrated. |
| `PROPOSED` | A recommended engineering decision. Not fact, not authorisation. |
| `UNRESOLVED` | Evidence is insufficient, contradictory, or absent. |

Confidence (`high` / `medium` / `low`) is recorded alongside, and is distinct
from classification.

## Evidence hierarchy

The project mandate defines a seven-tier hierarchy for upstream evidence
(original ROM behaviour first, researcher inference last). Formalising it,
assigning upstream artefacts to tiers, and adjudicating conflicts between them
is **R1 scope**, not R0. A preliminary proposal is recorded in
[GR-R1-000 placeholder](#evidence-hierarchy-deferred) and must not be treated
as settled.

## Evidence-hierarchy (deferred)

Deferred to R1. R0 records only which evidence bodies exist in the corpus
(`GR-R0-004`) and the corpus's own stated authority ordering
(`GR-R0-012`), which is upstream's ordering, not this project's.

## Phase documents

| Phase | Subject | Document | Disposition |
|---|---|---|---|
| R0 | Corpus preservation and inventory | [R0-corpus-inventory.md](R0-corpus-inventory.md) | CONDITIONAL PASS — **accepted, closed** |
| R1 | Reference architecture audit | [R1-reference-architecture-audit.md](R1-reference-architecture-audit.md) | CONDITIONAL PASS — **accepted, closed** (Part II: OD-R1-01…07) |
| R0-S | Supplemental corpus registration: nativeshvc | [R0S-nativeshvc-registration.md](R0S-nativeshvc-registration.md) | **registered** — `NSHVC@9f26b1e`, research access only |
| — | Corpus delta audit `6d93df1`→`f7e8a6a` | [CORPUS-DELTA-6d93df1-f7e8a6a.md](CORPUS-DELTA-6d93df1-f7e8a6a.md) | **adopted** `f7e8a6a`; reconstruction untouched |
| R2 | Hardware-independent semantic recovery | [R2-semantic-recovery.md](R2-semantic-recovery.md) | **24 packages, 343 requirements** — 14 recovered, 10 partial |
| R2 | Closure readiness and disposition basis | [R2-closure-readiness.md](R2-closure-readiness.md) | superseded by the formal audit below |
| R2 | **Formal closure audit** | [R2-closure-audit.md](R2-closure-audit.md) | **CLOSED — CONDITIONAL PASS** — 8 findings, C-01/C-03 carried forward |
| R3 | Content formats and ROM conversion | [supplemental ROM](R3-SUPPLEMENTAL-ROM.md) · [R3-content-formats.md](R3-content-formats.md) | **CONDITIONAL PASS — accepted by owner; closed** |
| — | Corpus delta audit `f7e8a6a`→`f4e5f42` | [CORPUS-UPDATE-f7e8a6a-f4e5f42.md](CORPUS-UPDATE-f7e8a6a-f4e5f42.md) | **adopted** `f4e5f42`; native video only |
| — | Corpus delta audit `f4e5f42`→`21d4d3d` | [CORPUS-UPDATE-f4e5f42-21d4d3d.md](CORPUS-UPDATE-f4e5f42-21d4d3d.md) | **adopted** `21d4d3d` (v1.5); release docs only |
| — | nativeshvc delta audit `9f26b1e`→`4bd88999` | [CORPUS-UPDATE-NSHVC-9f26b1e-4bd88999.md](CORPUS-UPDATE-NSHVC-9f26b1e-4bd88999.md) | **adopted** `4bd88999` (6.43.1); engine/render only |
| R4 | Carry-forward resolution | [R4-carry-forward-resolution.md](R4-carry-forward-resolution.md) | resolved/dispositioned US static scope; blocked remainders recorded |
| R4 | Modern engine architecture | [R4-architecture-research.md](R4-architecture-research.md) | **CONDITIONAL PASS** — final owner acceptance; all 14 ADRs accepted as conceptual directions; qualifications and deferred decisions retained |
| R4 | Architecture decision register | [R4-ADR-register.md](R4-ADR-register.md) | all 14 ADRs (ADR-R4-001–014) **accepted as conceptual directions** (D1–D5, 2026-12-31); no ADR pending |
| R4 | Owner decision review | [R4-owner-decisions.md](R4-owner-decisions.md) | D1–D5 decided — owner decision process complete; all options 1 except D2.1 option 2; conceptual only; no implementation or R5 authorization |
| R4 | R4 closure audit | [R4-closure-audit.md](R4-closure-audit.md) | **CONDITIONAL PASS — owner decisions D1–D5 recorded; no ADR pending** |
| R5 | Modding, extensibility and content authoring research | [R5-research.md](R5-research.md) | **CONDITIONAL PASS — OWNER DECISION PROCESS COMPLETE** — accepted by owner; qualifications A/B binding; domains A–L, 48 requirements, 14 scenarios; D1–D5 decided on 2026-12-31; all 16 R5 ADRs (ADR-R5-001–016) accepted as conceptual directions |
| R5 | Architecture decision register | [R5-ADR-register.md](R5-ADR-register.md) | all 16 ADRs (ADR-R5-001–016) **accepted as conceptual directions** (D1–D5, all sub-decisions option 1, 2026-12-31); no ADR pending; ADR-R5-012/015 qualified |
| R5 | Owner decision review | [R5-owner-decisions.md](R5-owner-decisions.md) | **D1–D5 decided 2026-12-31 — all option 1; owner decision process complete; conceptual only** |
| R5 | R5 closure audit | [R5-closure-audit.md](R5-closure-audit.md) | **CONDITIONAL PASS — D1–D5 decided; all 16 ADRs accepted as conceptual directions; owner decision process complete; stop here** |
| R6 | Historical research and accepted ADR reconciliation | [R6-reconciliation.md](R6-reconciliation.md) | R0–R5 reconciled; all 30 accepted ADRs represented; no unresolved material contradiction; qualifications A/B binding |
| R6 | **Consolidated requirements baseline (accepted and frozen)** | [R6-requirements-baseline.md](R6-requirements-baseline.md) · [R6-traceability.json](../../verification/research-integrity/R6-traceability.json) | **GR-REQ-BASELINE-01 ACCEPTED — FROZEN** 2027-01-01 from candidate revision `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2`; 62 requirements, 12 scope classes; 43 ready, 15 conditional, 3 deferred, 1 blocked; 451 historical identifiers traceable; incorporation-by-reference and mapping policy recorded |
| R6 | Logical architecture and responsibility model | [R6-logical-architecture.md](R6-logical-architecture.md) | 22 responsibility areas, dependency directions and prohibited relationships; no final classes/APIs/formats |
| R6 | Deferred decision register | [R6-deferred-decisions.md](R6-deferred-decisions.md) | 43 decisions: F1=0, F2=2, F3=19, F4=9, F5=3, F6=10 |
| R6 | Outstanding evidence and fidelity obligations | [R6-evidence-obligations.md](R6-evidence-obligations.md) | E-R6-01…15; evidence boundaries preserved; no original execution or captures |
| R6 | Implementation dependency graph and roadmap | [R6-implementation-roadmap.md](R6-implementation-roadmap.md) | M1–M13 acyclic dependency graph with hard/integration/verification/parallel classification; corrected critical path `M1→M2→M3→M4→M5→M8→M11→M13`; strengthened M4 ROM-free acceptance; continuous verification/security; planning does not authorize execution |
| R6 | Verification and acceptance strategy | [R6-verification-strategy.md](R6-verification-strategy.md) | Layered strategy and gates G1–G13; research-integrity tooling separate from future production verification |
| R6 | Engineering conventions and project boundaries | [R6-engineering-conventions.md](R6-engineering-conventions.md) | C++23/SDL3/Luau/AGPL-3.0 conventions, dependency ownership, determinism, security, provenance; no scaffolding |
| R6 | **Baseline freeze record and change-control policy** | [R6-baseline-freeze.md](R6-baseline-freeze.md) | **ACCEPTED — FROZEN** 2027-01-01; bounded final review A–E passed with no material blocker; owner authorization, accepted baseline/counts/ADRs/qualifications/architecture/deferred/evidence/roadmap/verification/prerequisites; lightweight change-control policy |
| R6 | **Implementation-entry decision record (R6-DEC-001)** | [R6-implementation-entry-decisions.md](R6-implementation-entry-decisions.md) | **ACCEPTED — OWNER SELECTIONS RECORDED 2027-01-01**; Option 1 for all D1.1–D1.6: CMake/presets/CTest, coarse architecture-aligned targets, validated C++23 subset with strict first-party diagnostics, project-managed pinned dependencies, staged three-platform policy, minimal CMake/CTest foundation gate |
| R6 | **M1 authorization record (R6-DEC-002)** | [R6-M1-authorization.md](R6-M1-authorization.md) | **ACCEPTED — OWNER AUTHORIZED 2027-01-01**; M1 Project Foundations authorized within documented scope and acceptance criteria; EnTT explicitly added as production dependency through baseline change control; M2–M13 unauthorized |
| R6 | Owner decision record | [R6-owner-decisions.md](R6-owner-decisions.md) | Baseline accepted and frozen; R6-DEC-001 accepted 2027-01-01 (Option 1 for D1.1–D1.6); R6-DEC-002 accepted 2027-01-01 (M1 authorized); EnTT authorized; no F1 blocker; no new ADR |
| R6 | R6 closure audit | [R6-closure-audit.md](R6-closure-audit.md) | **PASS** — bounded final review complete; `GR-REQ-BASELINE-01` accepted and frozen; no implementation authorized; stop here |

## Owner disposition identifiers

Owner instructions and clarifications are recorded with identifiers of the form
`OD-<PHASE>-<NN>`, distinct from researcher findings (`GR-...`). They are binding.
Where an owner disposition supersedes a research finding or question, the finding
keeps its identifier and gains a superseding note rather than being deleted.

| ID | Subject | Closes | Recorded in |
|---|---|---|---|
| OD-R0-01 | Inherited formatting configuration; EnTT/ECS/PSX not authorised | Q4 | R0 §8 |
| OD-R0-02 | Missing ROMs; static research continues; do not obtain ROMs | Q1 | R0 §8 |
| OD-R0-03 | Missing nativeshvc; comparative material, not a dependency | Q2 | R0 §8 |
| OD-R0-03A | nativeshvc available; registered `NSHVC@9f26b1e`, research access only | Q2 | R0S |
| OD-R0-04 | Licensing and provenance; CC0 is not blanket authorisation | Q3 | R0 §8 |
| OD-R0-05 | Upstream conversion pipeline is a resource, not a format mandate | Q5 (constrained) | R0 §8 |
| OD-R1-01 | GLM category removal accepted; neither authorised nor prohibited | Q10 (closed) | R1 Part II |
| OD-R1-02 | Original memory organization must not dictate engine boundaries | — | R1 Part II |
| OD-R1-03 | Scanline budgets get dedicated investigation | Q11 (promoted) | R1 Part II |
| OD-R1-04 | Field and battle interpreters are distinct execution models | — | R1 Part II |
| OD-R1-05 | Four RNG streams investigated independently | Q6 (folded) | R1 Part II |
| OD-R1-06 | Coverage matrix is depth, not completeness; all 30 in scope | — | R1 Part II |
| OD-R1-07 | Six-way evidence distinction; persistent verification register | — | R1 Part II |

## Evidence states (required by OD-R1-07)

Every research claim carries one of six evidence states, tracked in the
[verification register](VERIFICATION-REGISTER.md):

| Code | State |
|---|---|
| **S1** | Statically established implementation fact |
| **S2** | Statically derived behavioural semantics |
| **S3** | Upstream-reported verification |
| **S4** | Independently executed verification — **reachable for some activities**, see below |
| **S5** | Inference requiring runtime confirmation |
| **S6** | Unresolved behavioural question |

S2 must never be reported as S4. Upstream-reported results are always S3.

### S4 reachability is per-activity, not global

An earlier revision of this table described S4 as **currently unreachable**, full stop.
That over-stated the restriction. `OD-R0-03A` replaced the blanket prohibition with four
per-activity classes, so reachability depends on **what** is being verified:

| Class | What it needs | S4 possible? |
|---|---|---|
| **E1** | Statically resolvable | No — S4 is not the right state; S1/S2 apply |
| **E2** | Executable **without** the ROM or the port | **Yes** |
| **E3** | Requires execution against the ROM | No — blocked by `GR-R0-005` |
| **E4** | Requires ROM-resident data | No — blocked by `GR-R0-005` |

**Class E2 is where executed verification is available.** It has been used: the
`verification/hit_chance/` harnesses produce S4 for the **modelled primitives only**.

**Two limits on any S4 result, both load-bearing:**

1. **Scope.** An S4 result covers the primitives it exercised. It **does not propagate**
   to claims built on them. `PKG-HIT`'s percentages describe an enumerated input space,
   not gameplay.
2. **Eligibility is not verification.** Registering nativeshvc under `OD-R0-03A` did not
   reclassify a single activity. Reclassification requires actually performing the
   verification.

Neither reference corpus may be **built or run** to produce S4. Executing them is not
authorized; E2 verification uses independently authored harnesses instead.

## Standing conditions

R0 closed CONDITIONAL PASS. Three conditions are accepted as standing
characteristics of the research environment, not defects:

1. **Reference ROMs absent** (`GR-R0-005`). ROM-dependent execution, conversion,
   and verification cannot be performed. ROM images must not be obtained
   independently. Findings needing ROM-backed confirmation are marked
   `PENDING VERIFICATION` and carried forward.
2. **nativeshvc: research access only** (`GR-R0-006`, amended by `OD-R0-03A`). The
   original condition recorded it as *absent*. **That is superseded**: nativeshvc has
   since been made available and is registered (active pin `NSHVC@4bd88999`;
   historical registration `NSHVC@9f26b1e`) — see
   [nativeshvc registration](R0S-nativeshvc-registration.md). **`OD-R0-03`'s directive
   stands verbatim**: it is comparative material only, never a Gorgon Ritcher build or
   runtime dependency, and no code is copied from it (`OD-R0-04` applies more firmly
   under its AGPL-3.0 licence). It has **no authority on original game behaviour**.
   The condition's *substance* is unchanged; only the word "absent" is out of date.
3. **Licensing boundary unresolved by design** (`GR-R0-007`). Reconstructed game
   code is studied, never copied; every reuse decision must classify its source.

### Repository state note (raised during R2)

The R2 continuation authorization states that commits must not be pushed. **Commits
in this repository are reaching `origin/main` without a push being issued by the
research agent.** Observed facts:

- `git reflog show origin/main` records `update by push` for every commit, including
  ones created moments earlier.
- Commit `120a798` was authored `15:55:50` and its `origin/main` entry is timestamped
  `15:55:52` — a two-second interval.
- `.git/hooks` contains no non-sample hooks; `core.hooksPath` is unset; no push
  automation is configured in the repository.
- The research agent issued only `add`, `commit`, `log`, `status`, `reflog`, and
  `rev-parse`.

**The mechanism has not been identified.** It is not repository git configuration.
No attempt has been made to undo it: rewriting or force-pushing would be destructive
and is outside authorization.

**Consequence for readers:** treat `origin/main` as potentially ahead of what the
research agent intended to publish, and do not infer publication intent from remote
state. Research deliverables should be read from the commit history, not from the
remote's position.

## Documentation rules

- Every substantive technical finding carries an identifier, a statement, a
  classification, exact source references, implications, and confidence.
- No fabricated source references, function names, addresses, test results, or
  historical facts.
- Claims about files not inspected are not made. Where a file was sampled rather
  than read in full, the document says so.
- Upstream claims are reported as upstream claims, with their own stated
  limitations preserved.
- Contradictions are recorded, not silently resolved.

## Licensing status of this directory

This repository is AGPL-3.0. Research documents here describe upstream material
and cite paths and behaviour. They do not reproduce upstream reconstructed game
source code, and contain no ROM images, extracted assets, or generated original
game content. See `GR-R0-009` for an unresolved licensing conflict in the corpus
that bears on what may be reused.