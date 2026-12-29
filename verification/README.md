# Verification harnesses

Independently authored research artifacts. **These are verification tools, not engine
implementation.** Their presence authorizes nothing beyond testing a claim.

| Rule | |
|---|---|
| **No game code** | Nothing here is copied from either reference corpus. Models are transcribed by hand and are explicitly *models*, not reconstructions. |
| **No ROM data** | No cartridge bytes, no extracted assets, no derived content tables. |
| **No copyrighted content** | No text, sprites, palettes, maps or scripts from the game. |
| **Not S4 by default** | A harness verifies *model* properties. It does not verify original gameplay. Scope limits are recorded per harness. |

## Harnesses

| Directory | Subject | Evidence scope |
|---|---|---|
| [hit_chance/](hit_chance/) | The level-adjustment arithmetic of `CT@6d93df1:src/ct/battle/hit_chance.c` | S4 for modelled primitives only |

## Discipline required of every harness

Established after two defects in the first one nearly produced a wrong published
conclusion. See `hit_chance/README.md`.

1. Validate arithmetic primitives against **independent reference calculations**.
2. Validate **expected values** before interpreting a failure as a finding.
3. Use **bounded** loop counters; never compare an unsigned type against its own
   maximum.
4. Enable compiler diagnostics, including `-Wtype-limits`.
5. Apply an **execution timeout**.
6. Prefer **aggregate** results over unbounded diagnostic output.
7. Record reproducible commands, inputs, results, assumptions and limitations.
8. **Treat disagreement between two of your own programs as a bug in one of them**
   until proven otherwise.

## Relationship to the verification register

A harness result may support an **S4** classification for the property it actually
executes, with methodology, scope and limitations documented. It never supports S4 for
original gameplay behaviour, and it never substitutes for ROM-backed verification
(OD-R0-02).
