# R6 — Owner Decision Preparation

**Candidate baseline:** `GR-REQ-BASELINE-01` — **proposed only; not accepted or frozen**
**Date:** 2027-01-01

R6 prepares the candidate requirements and architecture baseline for owner review. This
document does not begin the owner decision process; the process starts only after the R6
completion report is reviewed and the owner explicitly authorizes it.

## 1. Owner-review status

- **Baseline identifier:** `GR-REQ-BASELINE-01` (proposed candidate).
- **Baseline status:** prepared for formal owner review; **not accepted and not frozen**.
- **R5 acceptance:** R5 is accepted as CONDITIONAL PASS — OWNER DECISION PROCESS COMPLETE
  at commit `c6603f6`; decisions D1.1–D1.4, D2.1–D2.3, D3.1–D3.4, D4.1–D4.4 and D5.1
  are all option 1; all 16 R5 ADRs are accepted as conceptual directions; Qualifications A
  and B remain binding.
- **R4 acceptance:** all 14 R4 ADRs remain accepted conceptual directions with their recorded
  qualifications and deferred decisions.
- **Total accepted ADRs represented:** 30 (`ADR-R4-001`–`ADR-R4-014`, `ADR-R5-001`–`ADR-R5-016`).
- **New ADRs proposed by R6:** none. R6 does not manufacture decision groups to repeat R4/R5
  acceptances and does not silently amend any accepted ADR.

## 2. Baseline-blocking decisions

**No baseline-blocking architectural decision remains.** No decision is classified F1 in
`R6-deferred-decisions.md`. The accepted R4/R5 directions, Qualifications A and B, and the R6
reconciliation are sufficient to approve `GR-REQ-BASELINE-01` without resolving every design
detail.

The candidate baseline is ready for a **single formal owner approval** of
`GR-REQ-BASELINE-01`. If approved, it becomes the prospective primary implementation
reference while historical research remains supporting evidence. Approval of the baseline
does not by itself authorize implementation; explicit authorization of the first
implementation milestone is separate.

## 3. Implementation-entry prerequisites (owner-visible)

These are F2 decisions in `R6-deferred-decisions.md`, not F1 baseline blockers:

| ID | Prerequisite | What the owner must decide or authorize | Earliest milestone |
|---|---|---|---|
| R6-DEC-001 | Build-system baseline, conventional C++ target layout, compiler/diagnostic policy baseline, dependency ownership rules and supported reference platform priorities. | Confirm or delegate the bounded M1 project-foundation choices; no architecture change is required. | M1 |
| R6-DEC-002 | First implementation milestone authorization and vertical-slice boundary. | Explicitly authorize M1 execution after baseline approval, including the expected evidence/deliverable boundary. | M1 |

Everything else that remains open is classified F3–F6 and does not block baseline approval or
M1: milestone-local design decisions (F3), evidence-dependent fidelity decisions (F4),
optional future capabilities (F5) and superseded/rejected questions (F6). Their counts and
details are in `R6-deferred-decisions.md`: F1 = 0, F2 = 2, F3 = 19, F4 = 9, F5 = 3, F6 = 10
(total 43).

## 4. Prepared owner review outcome (not yet approved)

Proposed single formal approval item:

> Approve `GR-REQ-BASELINE-01` as the candidate consolidated requirements and architecture
> baseline for Gorgon Ritcher, preserving all 30 accepted ADRs, Qualifications A and B,
> the deferred-decision register classifications, evidence boundaries and the proposed
> milestone roadmap, with implementation remaining subject to separate explicit milestone
> authorization.

This approval item is prepared only. The owner decision process has **not** begun, no
acceptance is recorded, and `GR-REQ-BASELINE-01` remains proposed until the owner reviews the
R6 completion report and gives explicit instruction.

## 5. Non-decisions preserved

The following are not reopened by R6: acceptance of R4/R5 ADRs, all R4/R5 owner decisions,
US ROM identity and authorization boundaries, corpus pins (`CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7`,
`NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d`), historical evidence classifications and
verification-register entries, and standing restrictions on implementation, original-game
execution, upstream converter/corpus execution, JP ROM use, captures, pushes and history
rewriting.
