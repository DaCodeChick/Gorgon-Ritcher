# R6 — Owner Decision Record

**Baseline identifier:** `GR-REQ-BASELINE-01`
**Status:** **ACCEPTED — FROZEN**
**Owner authorization:** R6 Final Baseline Review, Freeze and Implementation-Entry Preparation
**Acceptance date:** 2027-01-01
**Source candidate revision:** `65a0d1dea9bd5d20eaf228df77d4151c41dd12c2`
**Freeze record:** [R6-baseline-freeze.md](R6-baseline-freeze.md)
**R6-DEC-001:** accepted 2027-01-01 — all D1.1–D1.6 Option 1
**R6-DEC-002:** accepted 2027-01-01 — M1 authorized; EnTT owner-authorized production dependency
**M2 acceptance:** accepted 2027-01-01 at `a44720059f0ee0ce4c75ad159f2fb781fb772468`
**M3 authorization:** M3 — Content Identity, Resolution and Composition authorized 2027-01-01
**M3 acceptance:** accepted 2027-01-01 at `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`
**M4 authorization:** M4 — Campaign Lifecycle and ROM-Free Authored Campaign authorized 2027-01-01; M5–M13 and R7 remain unauthorized
**M4 acceptance:** accepted 2027-01-01 at `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`
**M5 authorization:** M5 — Host-Managed Event Execution and Luau Integration authorized 2027-01-01; M6–M13 and R7 remain unauthorized
**M5 acceptance:** accepted 2027-01-01 at `afacace256c8ee6aa1818160b219d93413738ed7`, including its engineering refinement; M6 implementation authorized after source-tree organization and C++23 engineering refinement; M7–M13 and R7 remain unauthorized
**M6 acceptance:** accepted 2027-01-01 at `888385342b8cec7bdd52289292ee2077afdfeaeb`, including its preimplementation engineering refinement; M7 implementation authorized; M8–M13 and R7 remain unauthorized
**M7 acceptance:** accepted 2027-01-01 at `6c98e7665a4aca4da1b55e0c2e981294c4badae3`, including its documented logical/synthetic scope and limitations; M8 implementation authorized; M9–M13 and R7 remain unauthorized

## 1. Owner-review status

- **Baseline:** `GR-REQ-BASELINE-01` accepted and frozen 2027-01-01 after the bounded
  final baseline review recorded in `R6-baseline-freeze.md`. No material
  baseline-blocking defect remains (F1 = 0).
- **R6-DEC-001 acceptance:** the owner selected Option 1 for D1.1–D1.6 on 2027-01-01;
  the foundational engineering conventions are recorded as accepted.
- **R6-DEC-002 acceptance:** the owner formally accepted R6-DEC-002 — M1 Implementation
  Authorization on 2027-01-01 and authorized M1 within its documented scope. M2–M13
  remain unauthorized. EnTT was explicitly authorized as a foundational production
  dependency alongside SDL3 and Luau and recorded through baseline change control.
- **R5 acceptance:** R5 is accepted as CONDITIONAL PASS — OWNER DECISION PROCESS COMPLETE
  at commit `c6603f6`; decisions D1.1–D1.4, D2.1–D2.3, D3.1–D3.4, D4.1–D4.4 and D5.1
  are all option 1; all 16 R5 ADRs are accepted as conceptual directions;
  Qualifications A and B remain binding.
- **R4 acceptance:** all 14 R4 ADRs remain accepted conceptual directions with their
  recorded qualifications and deferred decisions.
- **Total accepted ADRs preserved:** 30 (`ADR-R4-001`–`ADR-R4-014`,
  `ADR-R5-001`–`ADR-R5-016`), unmodified in substance.
- **New ADRs proposed by R6:** none. R6 does not manufacture decision groups to repeat
  R4/R5 acceptances and does not silently amend any accepted ADR.
- **Qualification A and Qualification B:** remain binding under the frozen baseline.

## 2. Baseline-blocking decisions

**No baseline-blocking architectural decision remains.** No decision is classified F1 in
`R6-deferred-decisions.md`. The accepted R4/R5 directions, Qualifications A and B, and
the R6 reconciliation were sufficient to accept and freeze `GR-REQ-BASELINE-01`.

The frozen baseline is the authoritative prospective implementation reference while
historical research remains supporting evidence. The separate authorization in
`R6-DEC-002` was accepted on 2027-01-01; M1 is authorized within its documented scope
and M2–M13 remain unauthorized.

## 3. Implementation-entry prerequisites (F2)

The two F2 prerequisites in `R6-deferred-decisions.md` remain correctly classified:

| ID | Prerequisite | State | Decision record |
|---|---|---|---|
| R6-DEC-001 | Foundational engineering conventions: D1.1 build system, D1.2 project organization, D1.3 compiler/diagnostics, D1.4 dependency ownership/acquisition, D1.5 reference platforms, D1.6 foundational verification/build acceptance. | **ACCEPTED — owner selected Option 1 for D1.1–D1.6 on 2027-01-01.** | [R6-implementation-entry-decisions.md](R6-implementation-entry-decisions.md) |
| R6-DEC-002 | M1 Project Foundations authorization and bounded scope. | **ACCEPTED — M1 authorized 2027-01-01.** M2–M13 remain unauthorized. | [R6-M1-authorization.md](R6-M1-authorization.md) |

Everything else that remains open is classified F3–F6 and does not block baseline
entry: milestone-local design decisions (F3), evidence-dependent fidelity decisions
(F4), optional future capabilities (F5) and superseded/rejected questions (F6). Counts
in `R6-deferred-decisions.md` remain F1 = 0, F2 = 2, F3 = 19, F4 = 9, F5 = 3, F6 = 10
(total 43).

## 4. Recorded owner decision group — R6-DEC-001

**R6-DEC-001 accepted 2027-01-01 — the owner selected Option 1 for every sub-decision:**

| Sub-decision | Selected option | Selected direction |
|---|---|---|
| D1.1 — Build System | **Option 1 — ACCEPTED** | CMake with CMakePresets and CTest |
| D1.2 — Project Organization | **Option 1 — ACCEPTED** | Coarse architecture-aligned targets with internal logical modules and deliberate interfaces |
| D1.3 — Compiler and Diagnostic Baseline | **Option 1 — ACCEPTED** | Validated portable C++23 subset with current reference toolchains and strict first-party diagnostics |
| D1.4 — Dependency Ownership and Acquisition | **Option 1 — ACCEPTED** | Project-managed pinned acquisition with provenance and offline rebuild after acquisition |
| D1.5 — Reference Platforms | **Option 1 — ACCEPTED** | Staged three-platform policy with Apple Silicon macOS as primary development platform |
| D1.6 — Foundational Verification | **Option 1 — ACCEPTED** | Minimal layered CMake/CTest foundation gate |

The full analysis and alternatives remain in `R6-implementation-entry-decisions.md`.
R6-DEC-002 was accepted on 2027-01-01; M1 is authorized within the scope recorded in
`R6-M1-authorization.md`, and M2–M13 remain unauthorized.

## 5. Non-decisions preserved

The freeze and this decision record do not reopen: acceptance of R4/R5 ADRs, all
R4/R5 owner decisions, Qualifications A/B, US ROM identity and authorization
boundaries, corpus pins (`CT@21d4d3d294a559fdac7b7f01661db0d1b462fdd7`,
`NSHVC@4bd88999197840fb145c3bacb028a2e7639bbf5d`), historical evidence classifications
and verification-register entries, or standing restrictions on implementation,
scaffolding, original-game execution, upstream converter/corpus execution, JP ROM use,
captures, pushes and history rewriting. The R6-DEC-001 selections are recorded all
Option 1 as above. R6-DEC-002 is accepted; M1 is authorized only within its documented
scope, and M2–M13 remain unauthorized.

## 6. R6-DEC-002 acceptance and EnTT authorization

**R6-DEC-002 accepted 2027-01-01** — the owner formally accepted **R6-DEC-002 — M1
Implementation Authorization** and authorized implementation of M1 — Project Foundations
within its documented scope and acceptance criteria. The same authorization explicitly added
**EnTT** as a foundational production dependency alongside SDL3 and Luau. This is a
material dependency addition recorded under the baseline change-control policy in
`R6-baseline-freeze.md` §5 and reflected in `REQ-GR-002`; no accepted ADR was changed.
EnTT is an implementation facility and must not become the governing engine
architecture. M1 is authorized; M2–M13, R7 and further research phases are not
authorized.

## 7. Post-M2 acceptance, engineering convention amendments and M3 authorization

On 2027-01-01 the owner formally accepted **M2 — Deterministic Core** as complete at
revision `a44720059f0ee0ce4c75ad159f2fb781fb772468`, including the refinement commits
`1d61baa53578e85cadf9f52276939e7cf5b7a77d` (first-party naming standardization),
`089a7da9c8819d3296b545ddc7133144e0a69ffd` (system-first dependency policy amendment)
and `a44720059f0ee0ce4c75ad159f2fb781fb772468` (deterministic-core refinement). The
reported M2 verification results (Debug, Release and ASan+UBSan CTest 13/13; research
validator 605/605; research-integrity regression tests 121; ROM synthetic tests 34;
cross-configuration headless reproducibility; clean pinned offline rebuild; no observed
first-party sanitizer diagnostics) were accepted for the verified primary development
platform and synthetic scenarios. Windows and Linux remain unverified. The documented
M2 limitations (finite EnTT generations, runtime ownership tokens, restoration epochs,
explicit snapshot restoration costs, single-threaded execution and partial semantic
mutations after failed ticks) were accepted. M2 is not reopened.

The same owner decision recorded four engineering convention amendments through this
change-control record:

1. Mandatory Doxygen-compatible first-party source documentation, with repository-root
   `Doxyfile`, optional `ct_docs` CMake target and no mandatory Doxygen dependency for
   ordinary builds (recorded in `R6-engineering-conventions.md`).
2. Mandatory repository-owned `.clang-format` conformance for first-party C++ source and
   headers, with explicit `ct_format` and non-mutating `ct_format_check` targets and no
   mandatory clang-format dependency for ordinary builds (recorded in
   `R6-engineering-conventions.md`).
3. Optional documentation generation and explicit formatting tooling as above; tool
   availability failure for an explicit request must be diagnosed clearly.
4. Dependency compatibility policy correction: reference pins remain reproducibility and
   fallback references, not automatic compatibility bounds. Compatibility is established
   from actual required APIs, representation/target requirements and compile/link/runtime
   verification; this correction is implemented and recorded under the R6-DEC-001 D1.4
   amendment in `R6-implementation-entry-decisions.md`.

**M3 — Content Identity, Resolution and Composition** is authorized from this revision
under the frozen baseline and roadmap, including the M3 acceptance criteria in
`R6-implementation-roadmap.md`. M4–M13 and R7 remain unauthorized. M3-local decisions
R6-DEC-005–R6-DEC-008 are resolved within the authorized M3 implementation and recorded
in the M3 engineering report; no accepted requirement or ADR is changed.

## 8. Post-M3 acceptance and M4 authorization

On 2027-01-01 the owner formally accepted **M3 — Content Identity, Resolution and
Composition** as complete at revision `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`, including
the accepted commits `da7896dec92b912a3d30a37108a38b8d62eff474`, `d209776ecfb38067adddb9cce5f98b83bdedf1bd`,
`58d1174dd13b61ce309168ce4a138a9a0dca8c7f`, `9785771d3691c5cef886651e80c8aeb8c24f5f86`,
`4096c9ae90bdc4362d4bbe609f8252cccffb9be6`, `a0120acd9f4ff9740d7bb7aa3f9573dcccbceff3`,
`4e98b7b93852304c5db478f77904b67761699de9` and `2f570ecbd6e7c3ae2ab5172a9989b79e3a758dde`.
The reported verification results (Debug, Release, ASan+UBSan and clean pinned offline
CTest 20/20; research-integrity validator 605/605; research-integrity regression tests
121; ROM synthetic tests 34; clang-format conformance 53/53; Doxygen zero first-party
warnings; cross-configuration deterministic headless and content-resolution outputs) were
accepted for the verified primary development platform, actual implementation and
synthetic scenarios. The documented M3 limitations (transport-neutral in-memory package
ingestion, synthetic content definitions, canonical identities without implicit aliases,
single-version package selection, non-cryptographic fingerprints and deferred production
content schemas) were accepted. M3 is not reopened.

The same owner decision authorized **M4 — Campaign Lifecycle and ROM-Free Authored
Campaign** as the only newly authorized implementation milestone under the frozen
baseline and accepted roadmap, including the M4 acceptance criteria, requirements,
ADRs, deferred decisions `R6-DEC-009`/`R6-DEC-010` and evidence obligations in the
accepted research records. M5–M13 and R7 remain unauthorized. M4-local decisions are
recorded in `docs/engineering/M4-campaign-lifecycle.md`; no accepted requirement or ADR
is changed.

## 9. Post-M4 acceptance and M5 authorization

On 2027-01-01 the owner formally accepted **M4 — Campaign Lifecycle and ROM-Free Authored
Campaign** as complete at revision `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`, including
the accepted implementation commits `c6cf036ad2ec40a79e4db1ac21d2921ea9018b33`,
`1933de1de0ae252dcefa1b171f661044d2b4340d`, `3c2edf4438cb92ea9aee09a72d54259baa00b54e`,
`4faf8a0439503e300561bec519dca0f18766ad38`, `8e7f56be3ab9d026a0ea0050414a13cf9388a66c`
and `a170f6dfd48313eb6db3a79f6174f5f34e04a4b1`. The reported verification results
(Debug, Release, ASan+UBSan and clean pinned offline CTest 24/24; research-integrity
validator 605/605; research-integrity regression tests 121; ROM synthetic tests 34;
clang-format conformance 61/61; Doxygen zero first-party warnings; cross-configuration
deterministic execution, authored-content changes without recompilation, independent
campaign sessions and content composition affecting campaign behavior) were accepted for
the verified primary development platform, actual implementation and Apple Silicon macOS
scope. The documented M4 limitations (bounded campaign progression, in-memory snapshots,
single-threaded execution, non-cryptographic fingerprints and the documented filesystem
trust model) were accepted. Acceptance establishes that the current editable content
representation satisfies M4; it does not mandate that representation for every future
production content family. M4 is not reopened.

The same owner decision authorized **M5 — Host-Managed Event Execution and Luau
Integration** as the only newly authorized implementation milestone under the frozen
baseline and accepted roadmap, including the M5 acceptance criteria, requirements,
ADRs, deferred decisions `R6-DEC-011`/`R6-DEC-021` and evidence obligations in the
accepted research records. M6–M13 and R7 remain unauthorized. M5-local decisions are
recorded in `docs/engineering/M5-scripting-execution.md`; no accepted requirement or ADR
is changed.

## 10. Post-M5 acceptance, engineering modernization and M6 authorization

On 2027-01-01 the owner formally accepted **M5 — Host-Managed Event Execution and Luau
Integration**, including its engineering refinement, at revision
`afacace256c8ee6aa1818160b219d93413738ed7`. The acceptance rests on the reported
verification evidence: Debug, Release, ASan+UBSan and clean pinned offline Release CTest
30/30; Doxygen zero warnings; clang-format 72/72; research-integrity validator 605/605;
research-integrity regression tests 121; ROM synthetic tests 34; architectural boundary
checks; preserved M2–M5 reference-output hashes; and 43/43 first-party translation units
sanitizer-instrumented with third-party dependencies not instrumented. The documented
limitations and deferred responsibilities were accepted, including shared-session VM heap
isolation, empirical budget calibration, third-party sanitizer coverage and
cross-platform verification. M1–M5 are accepted for their verified scope and are not
reopened without a demonstrated defect or explicit owner authorization.

The same owner decision authorized, in order: (1) source-tree organization refinement
consolidating first-party engine and application code into repository-root `include/` and
`src/` hierarchies while preserving logical module boundaries; (2) comprehensive
first-party C++23 engineering and code-quality refinement; (3) verification of those
refinements; (4) M6 implementation — Native field, world, actor and interaction systems
— under requirements `REQ-GR-014` and `REQ-GR-015` and the accepted ADRs identified in
the roadmap; and (5) complete M6 verification and reporting. The owner also established
standing source-tree and C++23 engineering requirements to be recorded in `AGENTS.md`
and the applicable authoritative engineering conventions. M7–M13 and R7 remain
unauthorized. No completed research phase is reopened and no unrelated architectural
redesign is authorized.

## 11. Post-M6 acceptance and M7 authorization

On 2027-01-01 the owner formally accepted **M6 — Native Field, World, Actor and
Interaction Systems**, including its preimplementation engineering refinement, at revision
`888385342b8cec7bdd52289292ee2077afdfeaeb`. The acceptance rests on the reported
verification evidence: Debug, Release, ASan+UBSan and clean pinned offline Release CTest
32/32; Doxygen zero warnings; clang-format 78/78; research-integrity validator 605/605;
research-integrity regression tests 121; ROM synthetic tests 34; architectural boundary
checks; preserved M2–M5 reference-output hashes and the documented M6 reference-output
hash; and 46/46 first-party translation units sanitizer-instrumented with third-party
dependencies not instrumented. The documented limitations were accepted, including Apple
Silicon macOS verification only, third-party sanitizer coverage limitations, disabled leak
detection in the reported macOS sanitizer run, existing M5 scripting and shared-VM
resource limitations, the preliminary field-world spatial representation and deferred
original-game compatibility and fidelity verification. M1–M6 are accepted for their
verified scope and are not reopened without a demonstrated defect or explicit owner
authorization.

The same owner decision authorized **M7 — Logical presentation, text, UI and audio
service integration** as the only newly authorized implementation milestone under the
frozen baseline and accepted roadmap, including the M7 acceptance criteria, requirements
`REQ-GR-019`, `REQ-GR-020`, `REQ-GR-021`, `REQ-GR-040`, `REQ-GR-041`, `REQ-GR-042`,
`REQ-GR-043` and `REQ-GR-044`, accepted ADRs `ADR-R4-007`, `ADR-R4-009`, `ADR-R4-010`
and `ADR-R5-015`, and deferred decisions `R6-DEC-012`, `R6-DEC-013` and `R6-DEC-014`.
M8–M13 and R7 remain unauthorized. M7-local decision resolutions are recorded in the M7
engineering records; no accepted requirement or ADR is changed.

## 12. Post-M7 acceptance and M8 authorization

On 2027-01-01 the owner formally accepted **M7 — Logical Presentation, Text, UI and
Audio Service Integration** at revision `6c98e7665a4aca4da1b55e0c2e981294c4badae3`. The
acceptance rests on the reported verification evidence: Debug, Release, ASan+UBSan and
clean pinned offline Release CTest 34/34; Doxygen zero warnings; clang-format 87/87;
research-integrity validator 605/605; research-integrity regression tests 121; ROM
synthetic tests 34; architectural boundary checks; preserved M2–M6 reference-output
hashes and the documented M7 reference-output hash; and 50/50 first-party translation
units sanitizer-instrumented with third-party dependencies not instrumented. The
documented limitations were accepted, including logical and synthetic presentation
verification rather than perceptual fidelity, deferred final rendering and audio backend
selection, preliminary logical visual, animation, effect, text, UI and audio schemas,
existing presentation-session snapshot/restore restrictions, Apple Silicon macOS
verification only, third-party sanitizer coverage limitations, disabled leak detection in
the reported macOS sanitizer configuration and existing scripting resource-isolation
limitations. M1–M7 are accepted for their verified scope and are not reopened without a
demonstrated defect or explicit owner authorization.

The same owner decision authorized **M8 — Battle simulation and replaceable gameplay
rules** as the only newly authorized implementation milestone under the frozen baseline
and accepted roadmap, including the M8 acceptance criteria, requirements `REQ-GR-016`,
`REQ-GR-017`, `REQ-GR-032`, `REQ-GR-033`, `REQ-GR-034` and `REQ-GR-035`, accepted ADRs
`ADR-R4-002`, `ADR-R4-003`, `ADR-R4-008`, `ADR-R4-013`, `ADR-R5-006`, `ADR-R5-008`,
`ADR-R5-012` and `ADR-R5-013`, and deferred decision `R6-DEC-015`. M9–M13 and R7 remain
unauthorized. M8-local decision resolutions are recorded in the M8 engineering records;
no accepted requirement or ADR is changed.
