# PKG-EAI — Enemy Action Selection and Auto-Targeting

| Field | Value |
|---|---|
| Package | PKG-EAI |
| R1 matrix row | inside row 6 |
| Status | **Partial.** Action selection and random targeting recovered; the enemy script *format* is not |
| Corpus | `CT@f7e8a6a` |
| Requirements | `REQ-EAI-001` … `REQ-EAI-014` |
| Connects to | `PKG-ASTR` (kinds 4–7), `PKG-RNG`, `PKG-BSCRIPT` |

Sources: `CT@6d93df1:src/ct/battle/enemy_script_steps.c:69-96,175-201,243-260`;
`enemy_actions_strike.c:226-236`; `enemy_actions.c:118-152`.

**Provenance note.** Behaviour is stated in prose and arithmetic. No source text is
reproduced (OD-R0-04).

## Summary

Enemy behaviour is **script-driven, not algorithmic** — there is no scoring function or
difficulty heuristic. Two findings carry weight:

1. **Action 4 forces a script part to restart**, which is how enemies get varied behaviour.
2. **Random party targeting uses rejection sampling over a 48-value draw**, so the number
   of RNG draws consumed **depends on who is still standing**.

---

## 1. Which action comes next

`BattleScriptFindAction` (`enemy_script_steps.c:77-96`, `C1:8C63`) branches three ways:

| Condition | Result |
|---|---|
| **An answer is due** | take the **first** action of the answer's part |
| **The part has not been begun** (current part number ≠ parts begun) | take the **first** action of the part |
| **Otherwise** | continue **where the script stopped** — *unless* the part starts with action 4 |

The header states it: *"An answer to a hit always starts with the part's first action, and
so does a part other than the last one run. Otherwise the script goes on where it stopped,
but if the part starts with action 4 it starts over."*

`REQ-EAI-001`.

## 2. Action 4 — the restart trigger

`START_OVER = 4` is the only action number named in the selector. When the part's opening
action is 4, the part's start position is **written back as the next action**, so the part
re-runs from the beginning.

**Action 4's own handler is empty.** Its header: *"Script action 04: nothing. The drawing of
one action out of four is done when it is prepared."*

So action 4 does nothing **when executed**; its effect is entirely in **preparation** — it
restarts the part, and something at preparation time selects among four possibilities.

**Established:** a part opening with action 4 **restarts** on entry. That is read directly
from the selector and is not in doubt.

**Unresolved:** *what* the restart randomises. Action 4's header says a draw of *"one action
out of four"* occurs when it is prepared, but that draw was **not located**. The only
`BattleRandomBetween` call in the enemy-script files is the targeting helper's (§3), which
draws over 48 values, not four.

**These two must be kept apart.** The restart is established to **occur**; the randomisation
is asserted only by a comment describing behaviour not yet found. It would be an unsupported
leap to say the restart "re-randomises". **Q32.**

`REQ-EAI-002`, `REQ-EAI-003`.

## 3. Random party targeting — rejection sampling

`any_member` (`enemy_script_steps.c:245-260`):

```
scan for any standing member; if none, return "nobody"
repeat:
    draw a value in 0..47
    candidate = (drawn low byte) >> 4        -- the high nibble
until the candidate is standing
record the candidate as the turn's target
```

### Why 48

The draw range is `0x30` = **48**, and only the **high nibble** is used. `48 = 3 × 16`, so:

| Drawn value | Nibble | Member |
|---|---:|---:|
| 0–15 | 0 | 0 |
| 16–31 | 1 | 1 |
| 32–47 | 2 | 2 |

**The three selection buckets are equal in size over the enumerated input domain.** The
range 48 is not arbitrary — it is the smallest multiple of 16 covering three members, so the
nibble extraction partitions 0–47 into three equal parts.

**What this does not establish is the distribution of the underlying RNG.** The enumeration
shows the *mapping* is balanced given a uniform input; it says nothing about whether
`BattleRandomBetween(48, 0)` actually produces a uniform distribution over 0–47. **Those are
separate claims and only the first is verified here.**

**This is a deliberate design decision and must be preserved.**

**Two things must not be conflated.** Substituting `draw % 3` for nibble extraction changes
the **mapping** from drawn value to outcome. It does **not** by itself change how many draws
are consumed, because both forms take one draw per iteration. **But** a different mapping
changes *which* values are rejected by the standing test, and rejection determines the draw
count. So a rewrite that looks equivalent can change the mapping **and**, through rejection,
the consumption. The two effects are distinct.

`REQ-EAI-004`, `REQ-EAI-005`.

### The redraw loop makes consumption variable

The `do/while` **re-draws whenever the chosen member is not standing**. So:

| Standing members | Draws per successful selection |
|---|---:|
| 3 | 1 expected (any pick succeeds) |
| 2 | **no explicit bound in the routine** |
| 1 | **no explicit bound in the routine** |
| 0 | 0 — the scan returns "nobody" before any draw |

**The routine contains no iteration limit.** That is a statement about the code as written,
**not** a claim that every draw sequence is reachable. With one standing member, reaching it
needs its index drawn repeatedly; whether the generator can produce such a sequence, and how
long that would take, is **not established**. Earlier wording said "unbounded", which implied
reachability. Corrected.

**This is a fifth conditional-consumption pattern**, and the first whose draw count has **no
explicit bound** in the routine examined. It joins the taxonomy in `CROSS-SUBSYSTEM` §1:

| Pattern | Instance |
|---|---|
| Unconditional | attack strength |
| Unconditional, scaled bound | draining |
| Remainder-gated | healing |
| Short-circuited | spoils |
| **Rejection-sampled, unbounded** | **enemy auto-targeting** |

**Consequence:** replaying a battle from a seed requires reproducing party state exactly,
because the draw count depends on it.

`REQ-EAI-006`, `REQ-EAI-007`.

### The high byte is carried, not used

The result packs the drawn value's high byte with the nibble. Since the range is 0–47, the
high byte is always **zero**, so the packing carries nothing on this path.

`REQ-EAI-008`.

## 4. Answering a hit

`BattleScriptTakeAnswer` (`enemy_script_steps.c:158-…`, `C1:8CD6`) prepares the **first**
action of an answer part. *"Prepares the first action of an answer to a hit."*

So being hit can trigger a scripted response, and that response **always starts from its
beginning** — it never resumes mid-part.

`REQ-EAI-009`.

## 5. Action readiness

`BattleScriptCheckAction` (`enemy_script_steps.c:175-…`, `C1:8CE0`) tests whether an action
can be done, consulting a per-action check and the enemy count. It reports ready or not-ready.

**The per-action check itself was not traced** — whether an enemy has the MP, is affected by
its condition, and similar gates. **Q33.**

`REQ-EAI-010`.

## 6. No algorithmic intelligence — scoped to the paths examined

**Scope statement.** This is a **negative finding over the execution paths examined**, not a
property of the whole system. Within action selection (`BattleScriptFindAction`), targeting
(`any_member`), and readiness (`BattleScriptCheckAction`), there is no scoring function, no
difficulty scaling, and no targeting heuristic beyond the random selection above; party state
is consulted only as "is standing".

**Not examined, and therefore not excluded:** the four `enemy_conditions_*.c` files decide
*whether* a script part holds and were not read; `enemy_actions_self.c` was not read; and
condition evaluation is a plausible home for state-dependent behaviour. **Broader coverage is
required before this generalises.**

Within that scope, variety comes from **script structure** — multiple parts, conditions,
action 4 restarts — rather than from a decision algorithm.

**A Gorgon Ritcher implementation must supply the same variety through data, not through a
smarter AI** — or consciously diverge.

`REQ-EAI-011`.

## 7. Requirements

| ID | Requirement | Class | Evidence | State |
|---|---|---|---|---|
| **REQ-EAI-001** | Action selection branches three ways: answer, unbegun part, or continue — with a restart exception. | ESSENTIAL | `enemy_script_steps.c:77-96` | S1 |
| **REQ-EAI-002** | **Action 4 forces its script part to restart** on entry. | ESSENTIAL | `enemy_script_steps.c:88-91` | S1 |
| **REQ-EAI-003** | Action 4's handler is **empty**; its effect is entirely at preparation. | ESSENTIAL | `enemy_actions_strike.c:232-236` | S1 |
| **REQ-EAI-004** | Random targeting draws over **0–47** and uses the **high nibble**. | ESSENTIAL | `enemy_script_steps.c:255-257` | S1 |
| **REQ-EAI-005** | **48 = 3 × 16 partitions the input domain into three equal buckets.** This establishes the *mapping*, not the uniformity of the underlying generator. | ESSENTIAL | `enemy_script_steps.c:255` | S1, enumeration over the input domain |
| **REQ-EAI-006** | Targeting **re-draws** until a standing member is found. | ESSENTIAL | `enemy_script_steps.c:254-258` | S1 |
| **REQ-EAI-007** | The routine contains **no explicit iteration bound**; the draw count depends on party state. **No claim is made that all draw sequences are reachable.** A fifth RNG consumption pattern. | ESSENTIAL | §3 | S1 |
| **REQ-EAI-008** | The drawn value's high byte is always zero on this path; the packing carries nothing. | ESSENTIAL | `enemy_script_steps.c:256` | S1 |
| **REQ-EAI-009** | An answer to a hit always starts from its part's **first** action. | ESSENTIAL | `enemy_script_steps.c:158-…` | S1 |
| **REQ-EAI-010** | Action readiness is gated by a per-action check that was not traced. | ESSENTIAL (gap) | `enemy_script_steps.c:175-…` | S1 |
| **REQ-EAI-011** | **Within the paths examined** — selection, targeting, readiness — there is no scoring, difficulty scaling, or heuristic targeting. **Not generalised**: condition evaluation and self-actions unread. | ESSENTIAL (scoped) | §6 | S1 |
| **REQ-EAI-012** | With no standing member, targeting returns "nobody" **without drawing**. | ESSENTIAL | `enemy_script_steps.c:249-252` | S1 |
| **REQ-EAI-013** | Enemy plain attacks and techniques share one execution path, differing only in the figures used. | ESSENTIAL | `enemy_actions.c:118-152` | S1 |
| **REQ-EAI-014** | Script part indexing, the enemy-slot doubling (`<< 1`), and bank switching are storage mechanisms. | HW-MECH | `enemy_script_steps.c:87,105` | S1 |

## 8. Open questions

| ID | Question |
|---|---|
| **Q32** | **Where does the "one action out of four" draw happen?** The only RNG call in the enemy-script files draws over 48 values, not four. It may be in a bank not examined, or in the preparation path traced elsewhere. |
| **Q33** | What does the per-action readiness check test? |
| **Q34** | What is the enemy script *format*? Parts, conditions, and actions are named but the encoding is not recovered. This is also `PKG-BSCRIPT`'s subject. |

## 9. Limitations

| Limitation | Effect |
|---|---|
| Nothing executed | All S1. The 48 = 3 × 16 uniformity was verified by arithmetic. |
| **The four-way draw is unlocated** | REQ-EAI-002's mechanism is established (restart) but its randomization step is not. **Q32.** |
| Script format not recovered | The *structure* of an enemy script is unknown; only the selection algorithm. **Q34.** |
| Self-actions not examined | `enemy_actions_self.c` — buffs, heals, and status effects enemies apply to themselves. |
| Condition handling not examined | The four `enemy_conditions_*.c` files decide *whether* a part holds; that is upstream of selection. |