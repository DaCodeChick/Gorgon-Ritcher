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
[R0 corpus inventory](R0-corpus-inventory.md), pinned at commit `6d93df1`
(tag `v1.3`). All repository-relative paths in this directory resolve against
that commit unless another commit is stated.

**The working checkout has moved ahead of the pin.** An external `git pull --ff`
advanced it to `f7e8a6a` (tag `v1.4`) during R2; the reflog records
`pull --ff --recurse-submodules --progress -- origin: Fast-forward`. **This was not
performed by the research.** Every finding in this directory cites `6d93df1` and
resolves against that commit; readers must not assume the working tree matches.

Verified at the time of writing: **every source file cited in R2 is byte-identical
between `6d93df1` and `f7e8a6a`.** The only changed file among those cited is
`docs/ct/native/ORIGINAL_BUGS.md` (1 line), and the specific line cited
(`:117`) is identical at both commits. **No R2 citation is invalidated by the
drift.** Native-port code (`native/ct/**`) is also unchanged.

**The delta was audited and the new revision adopted.** See
[corpus delta audit](CORPUS-DELTA-6d93df1-f7e8a6a.md). 29 files changed, all in the
native port, cinematics, touch input and documentation. **`src/ct/`, `asm/ct/`,
`config/` and `tools/` are byte-identical**, so no existing finding is affected.

**Citation policy:** new findings cite `CT@f7e8a6a`; existing findings **keep**
`CT@6d93df1` and remain accurate. Commit identifiers were not mechanically replaced.
Both revisions are load-bearing documents — a `6d93df1` citation must be resolved
against that commit, not the working tree.

**A corpus update is not adopted by moving the baseline.** It requires a bounded delta
audit establishing what changed, what did not, and whether unchanged code is
re-interpreted by changed callers.

`NSHVC` denotes the supplemental read-only checkout registered in
[R0S nativeshvc registration](R0S-nativeshvc-registration.md), pinned at commit
`9f26b1e`. It is engine research material only: not a build, runtime, or
architectural dependency, and **not authority on the original game's behaviour**.

Both corpora are read-only. Research never modifies either, checks out other
revisions, copies contents into this repository, or builds or executes either.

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
| R2 | Hardware-independent semantic recovery | [R2-semantic-recovery.md](R2-semantic-recovery.md) | in progress |
| R3 | Content formats and ROM conversion | not started | — |
| R4 | Modern engine architecture | not started | — |
| R5 | Modding and extensibility | not started | — |
| R6 | Requirements reconciliation | not started | — |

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
| **S4** | Independently executed verification — **currently unreachable** |
| **S5** | Inference requiring runtime confirmation |
| **S6** | Unresolved behavioural question |

S2 must never be reported as S4. Upstream-reported results are always S3.

## Standing conditions

R0 closed CONDITIONAL PASS. Three conditions are accepted as standing
characteristics of the research environment, not defects:

1. **Reference ROMs absent** (`GR-R0-005`). ROM-dependent execution, conversion,
   and verification cannot be performed. ROM images must not be obtained
   independently. Findings needing ROM-backed confirmation are marked
   `PENDING VERIFICATION` and carried forward.
2. **nativeshvc absent** (`GR-R0-006`). It is a comparative research subject,
   never a Gorgon Ritcher build or runtime dependency.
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