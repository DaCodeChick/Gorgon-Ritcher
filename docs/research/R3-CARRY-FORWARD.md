# R3 Carry-Forward Register — Consolidated

Every remaining R3 question, limitation, and verification
activity, consolidated from package carry-forwards, the
verification register, and the closure review. Transfer to a
later phase is **not** resolution; JP-ROM-dependent and
unauthorized-runtime-dependent items are explicitly blocked.

| ID | Origin | Question | Current evidence | Missing evidence | Static recovery possible? | Destination | Owner intervention? |
|---|---|---|---|---|---|---|---|
| CEVT-CF-01 | PKG-CEVT | Menu text-control handler semantics | Dispatch ROM-verified; world side recovered (§12) | Menu handler reading | Yes | PKG-CEVT cont. | No |
| CEVT-CF-03 | PKG-CEVT | Memory-operand state identity (width, ownership, lifetime, aliasing) | Address/category validated (1,585) | Handler-level recovery | Yes | PKG-STATE / PKG-EVENT | No |
| CEVT-CF-04 | PKG-CEVT | Inter-object call graph | Traversal follows intra-script flow only | Object-identity model join | Yes | PKG-EVENT | No |
| CEVT-CF-05 | PKG-CEVT | Scene-handover coordination (`$FF` < `$90`) | Boundaries identified; 31-instruction model delta | Scene entry tracing | Yes | PKG-CFIELD / PKG-CINEMA | No |
| CEVT-CF-06 | PKG-CEVT | JP dialogue, dispatch applicability, command usage | US only; `%at` shared directives | JP ROM | No | Blocked (JP ROM) | ROM supply decision |
| CEVT-CF-07 | PKG-CEVT | Gameplay-observed command coverage (population 7) | Structural populations 1–6 | Original-game execution | No | Blocked (runtime) | Execution authorization |
| CEVT-CF-08 | PKG-CEVT | Field-side scenery patch semantics | Rules stated | Per-piece joining quality | Yes | PKG-CFIELD | No |
| CEVT-CF-09 | PKG-CEVT | Regional sharing (3 same-address lists) | Address coincidence only | JP ROM byte comparison | No | Blocked (JP ROM) | ROM supply decision |
| CBTL-CF-01 | PKG-CBTL | Encounter composition location and generation | No converter path exists | ROM search against battle triggers | Yes | PKG-CBTL cont. | No |
| CIN-CF-01 | PKG-CINEMA | Individual scenes; ending selection | Containers + dispatch verified | Scene-part recovery; ending needs JP/runtime | Partially | PKG-CINEMA cont. | Ending: runtime/JP |
| CFIELD-CF-01 | PKG-CFIELD | Passability/field-side joining detail; JP place 0x58 | Passability recovered; JP blocked | JP ROM for regional | Partially | PKG-CFIELD cont. | JP: ROM supply |
| CART-CF-01 | PKG-CART | Animation timing/sequencing semantics | Time tables monotonic | Frame-step interpretation | Yes | PKG-CART cont. | No |
| CAUD-CF-01 | PKG-CAUD | Driver-level semantics (SPC700/DSP) | Musical content recovered structurally | Driver execution | No (out of authorized depth) | Dispositioned — not pursued | No |
| VER-011 | R2 | Per-address classification of 53,727 aliased bytes | Bounded disposition | Systematic source analysis | Yes | PKG-CSTAT (assigned) | No |
| VER-001…006 | R2 | Upstream equivalence certification | S3 only | Building/running corpus | No | Blocked (corpus execution) | Execution authorization |
| VER-012 | R2 | RNG state persistence across saves | Save list is ROM content | Save inspection | No | Blocked (ROM/save) | ROM supply decision |
| VER-020 | R2 | Field vs battle 256-byte permutation sameness | **Resolved (E4, US)**: bytes at `0xC0FE00` and `0xFDBA61` are identical 256-byte permutations | — | — | Closed | No |
| VER-022…026, 030–035, 038, 041 | R2 | Runtime observability questions | S1/S2 structure only | Execution | No | Blocked (runtime) | Execution authorization |

## Consequences for later phases

R4 architecture research may proceed on the recovered structural
and semantic findings. It must not assume: encounter generation,
ending selection, JP parity, runtime observability, or driver
semantics. CEVT-CF-03/04 and CBTL-CF-01 are statically
recoverable and should be attempted before any architecture
decision that depends on them.
