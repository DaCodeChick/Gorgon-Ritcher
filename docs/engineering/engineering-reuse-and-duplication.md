# Engineering Reuse and Duplication Review Procedure

This standing engineering convention supplements `AGENTS.md`. It defines the mandatory
review used before implementation, during implementation and before milestone
completion. It does not modify the frozen requirements baseline, accepted ADRs or
research records.

## Existing authoritative primitives

Before adding a mechanism, inspect the standard library, approved dependencies and
existing first-party owners:

- Core text, escaping, hashing, checked arithmetic and status helpers: `CT::Core`.
- Content identity/token validation and shared private content helpers under
  `src/content/`.
- Shared private authored-content parser helpers under `src/content_io/`.
- Shared private Luau allocator, bounded diagnostics, sandbox VM setup and compiler
  helpers under `src/scripting/`.
- EnTT access and deterministic entity handle validation through
  `CT::Sim::Detail::EntityStoreAccess` / `EntityStore`.
- Simulation, field and battle native components/services; do not add a parallel ECS.
- Test assertion and temporary-file helpers under `tests/`.

## Required review sequence

1. **Inventory:** list first-party headers, sources, tools, tests and verification
   scripts; exclude vendored dependencies, generated files, build outputs and protected
   research corpora.
2. **Automated discovery:** run
   `python3 verification/dry/duplication_review.py --summary` and, where practical, the
   detailed report. This tool normalizes comments/literals and reports deterministic
   cross-file token windows. It is a candidate finder, not a semantic verdict or a
   percentage gate.
3. **Semantic inspection:** examine implementation bodies and callers of each
   significant candidate. Record locations, existing implementations, similarities,
   semantic differences, ownership/dependency implications, consolidation decision,
   authoritative owner and verification requirements.
4. **Disposition:** consolidate genuinely equivalent mechanisms at the narrowest
   appropriate layer, or retain separate implementations with explicit rationale
   (security/execution policy, diagnostics, canonical format, ownership, failure
   semantics, deterministic ordering, independent verification or simplicity).
5. **Verification:** add focused regression coverage for consolidated mechanisms and
   run the milestone's full verification gate, including reference-output preservation
   and resource-budget checks where applicable.
6. **Evidence:** include the required reuse/duplication review in the milestone
   completion report; document intentionally retained significant duplication.

## Placement and non-goals

Use this order: standard library, approved dependency, existing first-party
implementation, then a new narrowly scoped shared implementation. Shared private
scripting or parsing infrastructure stays beside its implementation; it does not become
a universal `CT::Core` utility. Never merge runtimes, ECS domains or modules when their
security, lifecycle, failure, diagnostic, serialization or dependency contracts differ.
