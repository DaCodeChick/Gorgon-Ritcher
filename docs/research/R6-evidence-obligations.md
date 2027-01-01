# R6 — Outstanding Evidence and Fidelity Obligations

**Baseline:** `GR-REQ-BASELINE-01` (proposed candidate — not accepted or frozen)
**Date:** 2027-01-01

This document reconciles outstanding R3/R4 carry-forwards and VERIFICATION-REGISTER entries
into stable `E-R6-NN` obligations for the candidate baseline. It does not perform experiments,
reclassify evidence, capture visuals/audio, execute the original game, execute an upstream
converter or use a Japanese ROM. Existing S1–S6 evidence states, E1–E4 activity classes and
VER identifiers remain authoritative in [VERIFICATION-REGISTER.md](VERIFICATION-REGISTER.md).

## 1. Evidence sufficiency levels

| Level | Sufficient for | Not sufficient for |
|---|---|---|
| Conceptual architecture | Responsibility boundaries, dependency directions, abstract data/flow models and candidate requirements. | Implementation correctness or any original-runtime fidelity claim. |
| Implementation of modeled behavior | Deterministic synthetic tests of explicitly modeled semantics, arithmetic, state and contracts. | Complete original behavior, unobserved edge cases or equivalence. |
| Static content extraction | E4 claims about US ROM data shape, references and content populations within the inspected scope. | Runtime behavior, dynamic scheduling or complete equivalence. |
| Synthetic verification | Internal consistency, deterministic replay, negative/security/budget behavior and contract conformance of synthetic fixtures. | Original-game equivalence or independent establishment of original behavior. |
| Independently demonstrated original-game equivalence | Only evidence from separately authorized original-runtime/visual/audio/regional observation within the observed scope. | Claims beyond the authorized and observed scope; JP or release-wide claims without corresponding evidence. |

**Evidence-boundary statement.** A successful research-integrity check proves record structure
and traceability only. Static ROM analysis proves static content facts within its scope only.
Synthetic fixtures prove synthetic/internal expectations only. None of these establishes
original-game runtime, visual or audio equivalence, and none may be cited as such.

## 2. Obligation register

| ID | Obligation | Source / register references | Affected requirements | Current evidence and sufficiency | What would advance it | Blocks | Parallel with implementation? | New authorization required? |
|---|---|---|---|---|---|---|---|---|
| E-R6-01 | Independently observed original gameplay/differential equivalence evidence for original-profile claims. | VER-001–VER-006, VER-021–VER-026, VER-030–VER-036, VER-038–VER-043; ADR-R4-014/R5-016 | REQ-GR-014, REQ-GR-051, REQ-GR-053 | S1/S2 source-derived and E2/E4 modeled evidence sufficient for conceptual architecture and modeled behavior; no S4 original-runtime equivalence. | Separately authorized observed-runtime/differential activity with provenance-labeled results. | Release-quality original-game equivalence claims; not foundational engine architecture or M1–M10. | Only planning can proceed; execution/captures cannot until authorized. | yes |
| E-R6-02 | Event scheduling, continuation stack, equal-level discard, wait resumption, preemption and frame-deadline reachability. | VER-025, VER-026, VER-030, VER-031; CEVT-CF-01/04/05 | REQ-GR-015, REQ-GR-018 | Static source and US content establish modeled branches; in-play reachability/observability is S5/unresolved. | Authorized runtime observation or bounded behavioral experiments labeled separately from equivalence. | Exact original event-quirk fidelity claims; not generic event/field systems. | Modeled implementation can proceed with labeled assumptions. | yes for original runtime evidence |
| E-R6-03 | Battle arithmetic edge cases, barriers, hit/evasion probabilities, stale battle-product state and RNG persistence reachability. | VER-032–VER-036, VER-038, VER-041–VER-043; CBTL-CF-01 | REQ-GR-016, REQ-GR-017 | Fixed-width arithmetic models and E2 enumeration are strong for modeled primitives; runtime operand ranges and content reachability remain open. | Authorized runtime exercises and content-population analysis where permitted. | Exact battle fidelity claims in affected cases; not deterministic battle architecture or authored rules providers. | Batch/battle implementation can proceed with bounds recorded as F4. | yes for original runtime evidence |
| E-R6-04 | Original timing, cadence, throughput, scanline and presentation scheduling behavior in play. | VER-010, VER-021–VER-026; R4-006 | REQ-GR-003, REQ-GR-015, REQ-GR-018, REQ-GR-020 | Logical scheduling and profile policy are accepted; observational timing evidence is incomplete. | Authorized timing/visual observation and profile conformance testing. | Timing/visual fidelity claims; not deterministic logical clock. | Logical implementation can proceed independently. | yes for original runtime evidence |
| E-R6-05 | Original RNG stream behavior and persistence beyond US static scope. | VER-012, VER-013, VER-022, VER-033; PKG-RNG | REQ-GR-017, REQ-GR-018 | US static save list and stream semantics are bounded evidence; runtime and JP persistence equivalence are unverified. | Authorized original-runtime observation and, if pursued, JP evidence. | Full original RNG equivalence/JP claims; not deterministic RNG ownership architecture. | Logical RNG services can proceed; runtime verification waits. | yes for runtime/JP evidence |
| E-R6-06 | Regional/Japanese-version content, text, layout, script and data differences. | VER-014, VER-020, VER-028, VER-029, VER-049; R4/JP boundary | REQ-GR-023 | US-only static evidence; JP unexplored and JP ROM use unauthorized. | Separately authorized JP evidence and regional comparison. | Any JP profile compatibility/parity claim. | No; US profile and engine work proceed without JP. | yes |
| E-R6-07 | Original text, menu, world and help runtime layout/localization behavior. | VER-046; PKG-MENU/WORLD/ASTR; ADR-R4-007 | REQ-GR-019, REQ-GR-044 | Static content references and command tables are available; runtime layout/localization observation is not independent. | Authorized runtime text/layout observation and locale fixtures. | Exact text/layout fidelity claims; not logical text/localization services. | Logical text/UI services can proceed. | yes for original runtime evidence |
| E-R6-08 | Original scene selection, ending behavior and cinematic playback fidelity. | VER-045; CIN-CF-01 | REQ-GR-015, REQ-GR-020 | Static dispatch/content evidence is partial; runtime ending/scene behavior is not observed. | Authorized original-runtime scene/ending observation. | Exact scene/ending fidelity claims; not generic scene handover architecture. | Scene/handover design can proceed. | yes |
| E-R6-09 | Original visual fidelity: palette rounding, blending, clipping, scanline effects and pixel-level reference tolerance. | VER-044, VER-045; CFIELD-CF-01; ADR-R4-009 | REQ-GR-020, REQ-GR-041 | Logical semantics are accepted; original visual captures and pixel comparison are blocked. | Separately authorized visual reference evidence and bounded comparison criteria. | Pixel-level visual fidelity claims; not backend-neutral logical presentation or modern capabilities. | Logical presentation and provider contract can proceed. | yes |
| E-R6-10 | Original audio fidelity, driver semantics, cue/music/transition/loop faithfulness and original-music representation. | VER-003, VER-015; CAUD-CF-01; ADR-R4-010 | REQ-GR-021, REQ-GR-043 | Audio evidence is conditional; no SPC/DSP emulation requirement; original-music representation deferred. | Separately authorized audio evidence and bounded representation evaluation. | Perceptual/original audio fidelity claims and final music encoding; not logical cue/music policy. | Logical audio architecture can proceed. | yes |
| E-R6-11 | Rendering backend feasibility and modern capability proof without restricting to a lowest common subset. | ADR-R4-009/R5-015 deferred; ADR-R4-014 | REQ-GR-040, REQ-GR-041, REQ-GR-042, REQ-GR-056 | Qualification B sets direction; concrete backend/shader/effect choices and prototypes are unauthorized. | Authorized backend feasibility work during M7 and capability contract tests. | M7 backend realization and modern performance claims; not baseline approval or logical capability model. | Logical contract and negotiation design can proceed in parallel; prototype needs authorization. | yes for prototype work |
| E-R6-12 | Synthetic fixture independence and provenance labeling for verification results. | R3/R4 synthetic harness baseline; ADR-R4-014/R5-016 | REQ-GR-011, REQ-GR-051, REQ-GR-052, REQ-GR-054 | Synthetic fixture methodology is conceptual; production fixture format/harness are not selected. | Fixture-provenance design and synthetic test suite within authorized milestones. | Acceptance evidence quality if provenance is missing; not architecture. | Yes; fixture design can proceed alongside implementation. | no for synthetic work; authorization applies to any runtime evidence |
| E-R6-13 | Previously documented unresolved semantic questions and partial carry-forwards not covered above. | R3/R4 carry-forward remainder; CEVT-CF-06/07/09, CFIELD-CF-01, CIN-CF-01, CAUD-CF-01 | REQ-GR-014, REQ-GR-015, REQ-GR-016, REQ-GR-017, REQ-GR-018, REQ-GR-019, REQ-GR-020, REQ-GR-021 | US static dispositions resolve bounded state/RNG facts; several behaviors remain partial, blocked or source-silent. | Bounded investigation per question; original-runtime evidence where authorization permits. | Specific profile features/fidelity claims depending on the question; not foundational engine requirements. | Some analysis can proceed; runtime/capture work waits for authorization. | Case-by-case; original execution/captures yes |
| E-R6-14 | Original-save import and optional platform/distribution capabilities. | R4-037, R5-035 deferred; ADR-R4-012/R5-006 | REQ-GR-045, REQ-GR-057 | Explicitly deferred optional capability; semantic save architecture does not require original SRAM conversion. | Separate future authorization, mapping and validation. | Only optional original-save import/distribution tooling; not initial engine or CT profile. | Not on critical path; defer. | yes if pursued |
| E-R6-15 | Upstream rebuild/equivalence and corpus/upstream-converter execution confidence. | VER-001–VER-006; OD-R0-04 boundaries | REQ-GR-051, REQ-GR-053, REQ-GR-054 | Upstream S3 reports are reference only; corpus/upstream execution is unauthorized. | Separately authorized bounded corpus/equivalence activity where permitted. | Confidence in whole-reconstruction claims, not native engine architecture or static E4 content facts. | No; research baseline relies on preserved S1/S2/E4 classifications. | yes |

## 3. What the obligations block

- **Foundational engine work (M1–M5, M9, M12):** no E-R6 obligation blocks architecture or
  implementation. Synthetic/semantic verification remains authorized within project scope, and
  original conclusions remain properly labeled.
- **Specific profile features (M6–M8, M11):** profile behavior can be implemented from modeled
  S1/S2/E4 evidence with explicit bounds; E-R6-02, E-R6-03, E-R6-04, E-R6-07, E-R6-08,
  E-R6-09, E-R6-10 and E-R6-13 block *fidelity claims* for affected behaviors until evidence is
  available, not the underlying generic engine services.
- **Converter features (M10):** conversion of supported static families proceeds from E4/S1/S2
  modeling; unsupported/unknown constructs fail explicitly. E-R6-01 and E-R6-13 limit claims of
  complete original behavioral equivalence, not static conversion of supported content.
- **Compatibility claims:** E-R6-06 blocks any JP compatibility/parity claim; E-R6-05 limits
  full RNG/save-equivalence claims beyond US static scope; E-R6-10 limits audio-equivalence
  claims.
- **Release-quality fidelity claims (M11/M13):** E-R6-01–E-R6-10, E-R6-13 and E-R6-15 remain
  mandatory evidence gates for any equivalence statement; none may be waived by a passing
  research-integrity validator, static analysis or synthetic test.

The obligations can be investigated in parallel with implementation only after separate
authorization where they involve original-game execution, upstream converter/corpus execution,
JP ROM, original captures or backend/audio prototypes. R6 did not perform any such activity.
