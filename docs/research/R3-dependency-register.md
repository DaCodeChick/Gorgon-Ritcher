# R3 Dependency Register — Content-Level References

| Field | Value |
|---|---|
| Phase | R3 |
| Source | `CT@f7e8a6adf6aeebb2cccfbcb19fa9998e46cf7997` (v1.4) |
| Evidence | **S1 / S2 — static.** Nothing executed. |
| Status | **In progress — initial trace** |

## 1. What this register is, and what PKG-CONV's claim was not

PKG-CONV concluded that content categories are "largely independent", on evidence about **import
structure**. That did not follow: references between sections are *data*, not code, and no import
table would reveal them.

This register traces **actual references between emitted content**. The first trace already
contradicts the earlier inference.

## 2. A traced dependency, end to end

`place_records` — a 14-byte record per place, laid out as four bytes, two 16-bit values, five bytes,
and one pad.

**Three separate modules consume it**, each re-declaring the layout rather than importing it:

| Consumer | What it does with the record |
|---|---|
| `field_sides.py` | iterates every record to build field-side content |
| `the_end.py` | reads **one specific place** by index, for the ending |
| `world_script.py` | reads two named fields and follows them onward |

**The layout string is written out three times** — once where the record is produced, twice where it
is read. A change to the record's shape must be made in three places, and nothing enforces that they
agree. **That is a concrete, observed duplication hazard**, not a hypothetical one.

### The chain, traced

```
place_records[n]
   ├─ field RECORD_PLACES (offset 21) → index into the places table → unpacked place data
   └─ field RECORD_SCRIPTS (offset 22) → index into the scripts table → script content
```

A single place record therefore reaches into **two further content domains** — the place geometry and
the script — through indexed indirection rather than by embedding.

## 3. `0xFF` is a sentinel, not a value

The place table declares `NOTHING = 0xFF` alongside its size. **A record field holding `0xFF` means
"no such thing"**, and readers must test for it before following the index.

This matters for conversion: an index field that is really a sentinel will produce a wildly wrong
address if treated as an offset, and the failure is silent.

## 4. Declared couplings between sections

Twenty modules register their sections as version-shared, and some register them **in groups** —
sections that must be handled together. The largest:

| Group size | Example group |
|---|---|
| 6 | enemy records, enemy loot, enemy scripts, script parts, script conditions, script actions |
| 5 | attack steps, enemy techniques, enemy blows, added effects, strike areas |
| 5+ | hit-point gains, magic-point gains, character growth, experience-for-level, technique points |

**These groups are the tool's own statement of coupling.** They say: these sections diverge together
between regions, so they must be emitted or shared as a unit.

## 5. What the trace shows so far

| Claim | Status |
|---|---|
| Content categories are independent | **contradicted** — `place_records` reaches three modules |
| Sections reference one another by index | **confirmed** |
| Layouts are re-declared rather than shared | **confirmed** — three copies of one layout |
| Sentinels are used in index fields | **confirmed** — `0xFF` |
| Coupling is declared in groups | **confirmed** — up to six sections |

## 5a. Interpreter ownership, first trace

The object/scene script space dispatches on a command byte whose **high nibble selects a kind and
whose low nibble selects a variant**. That is the same nibble-splitting pattern R2 found in the screen
script, now seen in a second interpreter — so it is a **convention of the game's script encodings**,
not a one-off.

Scene content emits its own script sections (`scene_script_starts`, `scene_scripts`) alongside
presentation content (`scene_letter_tiles`, `scene_digits`, `scene_sines`). **A scene therefore owns
both the program and the art it draws with** — a lifecycle coupling that a per-category conversion
would sever.

## 6. Not yet traced

| Dependency kind | State |
|---|---|
| Script entry points and interpreter ownership | **partially traced** — nibble dispatch and scene-owned scripts observed |
| Persistent versus transient state dependencies | not traced |
| Object and scene lifecycle dependencies | not traced |
| Cross-interpreter invocation and synchronisation | **partially traced** — R2 established that scene-script commands write the frame lists that another interpreter executes |
| Dialogue and regional text variants | not traced |
| References into battle, animation, audio, cinematic content | not traced |
| Extraction / relocation / transformation boundaries | partially traced |
| ROM-dependent blockers | recorded per item below |

## 7. ROM-dependent verification blockers

Every dependency traced here is **structural** — what references what, and where. None is
**behavioural**: whether a given reference resolves at run time, whether a sentinel is ever reached,
whether a script entry point is ever used. Those need the ROM and remain blocked.

**A recovered reference is a specification of where content points, not proof that it resolves.**

## 8. What this register does not decide

It records **relationships**. It does not choose a native schema, an intermediate representation, a
serialization format, or a Luau translation strategy. Whether indexed indirection should be preserved
as indirection, resolved at conversion time, or replaced by direct reference is **R3-Q3** and is not
decided here.