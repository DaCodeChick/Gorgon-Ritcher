# DRY candidate review helper

`duplication_review.py` is a small standard-library-only review aid. It reports
deterministic cross-file normalized token-window candidates for first-party C++ source
under `include/`, `src/`, `tools/` and `tests/`; it excludes vendored dependencies,
generated files, build outputs and research records. It does not enforce a duplication
percentage and does not replace semantic review.

Run from the repository root:

```sh
python3 verification/dry/duplication_review.py --summary
python3 verification/dry/duplication_review.py
```

Every candidate is inspected for source locations, semantic similarity/differences,
ownership and dependency implications, consolidation justification, authoritative
implementation and verification needs. Required declarations, conventional accessors,
necessary repetitive assertions, independent verification implementations and distinct
security or diagnostic contracts may be intentionally retained with rationale.
