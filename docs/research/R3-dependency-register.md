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

## 2. A correction: two records, not one

**An earlier version of this register attributed fields at offsets 21 and 22 to `place_records`, a
14-byte record. That is impossible: a 14-byte record has no offset 21.** The two offsets belong to a
*different record entirely*, and the register had merged them.

**These are two unrelated records, on opposite sides of the conversion boundary.**

| | World record | Place record |
|---|---|---|
| **Exists in the ROM?** | **yes** | **no — it is produced by the converter** |
| Size | **23 bytes** | **14 bytes** |
| Where read | `0xC60000 \| records[world]`, as bytes | from the converter's own packed output |
| Named fields | offsets **21**, **22** | none named; consumed by position |
| Consumers | world script | field sides; the ending |

The offsets belong to the **world record**, which is ROM-side. The **place record** is an
*extracted intermediate representation* — something the converter builds and then re-reads. Nothing
in the cartridge is a 14-byte place record.

## 3. Seven representations, kept apart

Original storage layout and converted layout are not interchangeable, and conflating them is how the
error above happened. The distinctions this register must maintain:

| # | Representation | Example |
|---|---|---|
| 1 | **Original ROM representation** | the 23-byte world record in the cartridge |
| 2 | **Source record offsets** | 21 and 22 within *that* record |
| 3 | **Extracted intermediate** | the place record the converter assembles |
| 4 | **Converted record layout** | its 14-byte packed form |
| 5 | **Converted field offsets** | positions within the packed form |
| 6 | **Logical field identifiers** | `RECORD_PLACES`, `RECORD_SCRIPTS` |
| 7 | **Consumer-side interpretation** | how a reader resolves what it finds |

**A logical identifier does not carry its representation.** `RECORD_PLACES` names a field of the
*world* record; reading it as though it indexed the place record produces a field that does not
exist.

### The world record's chain, correctly stated

```
world record (23 bytes, ROM)
   ├─ byte 21 → index into the places table (10-byte entries) → decompressed place data
   └─ byte 22 → index into the scripts table (10-byte entries) → decompressed script data
```

Both destinations are resolved by **indexing a 10-byte-entry table, then decompressing** what it
points at. The indirection is real; it simply does not involve the place record.

### The place record's consumers, correctly stated

**One producer and two consumers.** The layout string is written out three times: once where it is
produced, once per consumer:

| Consumer | Use |
|---|---|
| `field_places.py` | **produces** it |
| `field_sides.py` | iterates every record |
| `the_end.py` | reads one place by index, for the ending |

**The duplication is a converter-side hazard**, not a property of the original data. It is still
worth recording: a change to the record's shape must be made in three places with nothing enforcing
agreement.

### Two access modes, not one

The two consumers reach the record **differently**, and the distinction matters because it changes
what a conversion must preserve:

| Consumer | Mode | What it means |
|---|---|---|
| `field_sides.py` | **iterates every record** | the record set is traversed in full |
| `the_end.py` | **selects one by index** | a single place is named by a constant and read directly |

**Direct consumption** — taking a record and interpreting its fields — is what `field_sides.py`
does. **Indexed selection** — naming a record and reading it — is what `the_end.py` does.

Only indexed selection creates a *reference* that could dangle. Direct iteration cannot point at a
record that does not exist; it can only see fewer or more of them. **A conversion that treats both
as "reading a record" loses that difference**, and with it the question of whether the ending's
named place survives a renumbering.

## 3b. `0xFF` as a sentinel — bounded

`NOTHING = 0xFF` is declared alongside the place count and used on **place-record fields**, which
consumers access by position.

**An earlier version said an unrecognized sentinel "would produce a wildly wrong address, and the
failure is silent." That claim is withdrawn.** Every consuming path examined **tests for the sentinel
before dereferencing**:

| Site | What it does |
|---|---|
| `field_places.py` | builds sets *minus* the sentinel; a count skips sentinel rows |
| `field_sides.py` | four sites, each an explicit guard before use |

So the examined code recognises it. What the evidence does **not** establish is the consequence
anywhere else — there is no examined path lacking the guard, so nothing can be said about a path that
omits it.

**Recovered:** a sentinel exists, on specific fields, with specific meanings, and consumers check it.
**Not recovered:** that failing to check it fails silently or unsafely. That describes code nobody
wrote, not the original.

## 3c. What a shared-version declaration does and does not establish

Sections are registered as version-shared, sometimes **in groups** — up to six at once:

| Group size | Example |
|---|---|
| 6 | enemy records, enemy loot, enemy scripts, script parts, script conditions, script actions |
| 5 | attack steps, enemy techniques, enemy blows, added effects, strike areas |
| 5+ | hit-point gains, magic-point gains, character growth, experience-for-level, technique points |

**What a group establishes: a converter-side grouping convention.** The registering module is saying
these sections are handled together for the purpose of version sharing.

**What it does not establish**, without further evidence:

| Claim | Supported? |
|---|---|
| the members diverge **simultaneously** between regions | **not established** |
| they must be **emitted atomically** | **not established** |
| they are **runtime lifecycle-coupled** | **not established** |
| they must be **co-located** in a native content package | **not established** |

**The mechanism's semantics and its consumers have not been traced.** Until they are, a group is
evidence of a *build-time convention*, and nothing more.

The same caution applies to extraction relationships. A module emitting both scene scripts and
presentation assets shows an **extraction** relationship. It does not show exclusive ownership, a
shared lifetime, or a runtime dependency.

**And independent conversion is not thereby precluded.** Cross-category dependencies require that
those dependencies be *preserved and correctly resolved*, not that conversion happen in one piece.
Nothing here decides an architecture.

## 3d. Structured dependency entries

Each material dependency carries a stable identifier. **Dependency kind is a distinct axis**: a
structural reference is not an extraction dependency, and neither is a runtime dependency.

---

### DEP-001 — world record → place data

| Field | Value |
|---|---|
| **Kind** | structural reference |
| **Source domain** | world script content |
| **Source representation** | **23-byte ROM record** (original storage) |
| **Source location** | byte **21** of that record |
| **Destination domain** | place geometry |
| **Reference encoding** | a byte index |
| **Resolution mechanism** | index into a table of 10-byte entries, then decompress the pointed-to block |
| **Sentinel semantics** | not established for this field |
| **Regional applicability** | **not established** |
| **Boundary** | ROM → extracted; the table is decompressed at extraction |
| **Consumer** | world script builder |
| **Evidence** | `world_script.py` — source-derived |
| **Verification** | **structural only** — whether any shipped record uses this field is ROM-dependent |

### DEP-002 — world record → script data

| Field | Value |
|---|---|
| **Kind** | structural reference |
| **Source domain** | world script content |
| **Source representation** | **23-byte ROM record** (original storage) |
| **Source location** | byte **22** of that record |
| **Destination domain** | script content |
| **Reference encoding** | a byte index |
| **Resolution mechanism** | index into a table of 10-byte entries, then decompress the pointed-to block |
| **Sentinel semantics** | not established for this field |
| **Regional applicability** | **not established** |
| **Boundary** | ROM → extracted; the table is decompressed at extraction |
| **Consumer** | world script builder |
| **Evidence** | the same call site as DEP-001, a separate statement within it — `world_script.py`, script-list construction; source-derived |
| **Verification** | **structural only** — shipped-data usage is ROM-dependent |

DEP-001 and DEP-002 share a call site but are **separate references**: distinct fields, distinct
destination tables, distinct content domains. They are recorded separately because a conversion may
preserve one and not the other.

### DEP-003 — place record: producer → consumers

| Field | Value |
|---|---|
| **Kind** | **extraction dependency** |
| **Source domain** | field place content |
| **Source representation** | **14-byte converter-produced record** — *not a ROM representation* |
| **Source location** | the record as a whole |
| **Destination domain** | field-side content; ending content |
| **Access mode** | **two distinct modes, not one** — see below |
| **Reference encoding** | none — neither consumer dereferences an index held in the record |
| **Sentinel semantics** | fields carry `0xFF` for "no such set / no such sheet"; **consumers test before use** (§3b) |
| **Regional applicability** | declared version-shared; **simultaneity not established** (§3c) |
| **Boundary** | produced and consumed entirely on the converter side |
| **Consumers** | **two** — `field_sides.py`, `the_end.py`. `field_places.py` is the **producer**, not a consumer. **The layout string is written three times.** |
| **Evidence** | source-derived |
| **Verification** | structural; the duplication is an observed converter-side hazard |

### DEP-004 — scene scripts and scene presentation assets

| Field | Value |
|---|---|
| **Kind** | **extraction relationship** — *not* a runtime dependency |
| **Source domain** | scene content |
| **Observation** | one module emits both the scene's scripts and the art it draws with |
| **Established** | that they are extracted together |
| **NOT established** | exclusive ownership, shared lifetime, or runtime dependency |
| **Evidence** | source-derived |

---

## 3e. Dependency kinds, kept apart

| Kind | Means | Established by |
|---|---|---|
| **Structural reference** | content A names content B | reading the field |
| **Extraction dependency** | A and B are produced together | the emitting module |
| **Runtime dependency** | B must exist for A to execute | **not established for any entry here** |
| **Lifecycle dependency** | A and B live and die together | **not established** |
| **Synchronisation** | A and B advance together | **not established** |

**A structural reference does not establish that a shipped reference is valid or reachable.** And
conversely: **lack of ROM access does not prevent recovering how a reference resolves** — the
mechanism is in the code, and DEP-001 and DEP-002 are recovered on that basis.

## 5. What the trace shows so far

| Claim | Status |
|---|---|
| Content categories are independent | **contradicted** — `place_records` reaches three modules |
| Sections reference one another by index | **confirmed** |
| Layouts are re-declared rather than shared | **confirmed** — three copies of one layout |
| Sentinels are used in index fields | **confirmed** — `0xFF` |
| Coupling is declared in groups | **observed** — up to six sections; **semantics untraced**, see §3c |

## 5a. Interpreter ownership, first trace

The object/scene script space dispatches on a command byte whose **high nibble selects a kind and
whose low nibble selects a variant**. That is the same nibble-splitting pattern R2 found in the screen
script.

**Bounded to the two interpreters examined.** The field-event, battle-script and animation-script
families have not been checked for this pattern, so it is not established as a convention across all
five. Nor does a shared *encoding* convention imply shared *execution* semantics — two interpreters
can split a byte the same way and mean different things by it.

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
## 4. R3 closure reconciliation

This register remains the authoritative trace for content-level
references. PKG-XREQ §3 records the package-level dependency
graph; the two are complementary, not duplicative. R3 findings
that extend the trace:

- Field-script pointer table (`0xFCF9F0`, 513 u24) → place-record
  script index (record offset 8) → decompressed script block.
  Resolved by place-record usage (496 distinct) minus the US skip
  set. E4.
- `$B8` address operand → dialogue list table (26 entries) →
  numbered list. All 443 US occurrences resolve. E4.
- `$48`–`$4E` address operands → converter memory-place table
  (34 ranges). All 1,585 US occurrences classify. E4.
- Layout index (place record offset 4) → layout pointer table
  `0xF61E00` (201 entries); ground/over-set indices → tile-set
  tables. E4 cardinalities in PKG-CFIELD.
- Enemy script offset table (`0xCC8B08`, 256 u16) → bank `0xCC`
  script stream. All 256 decode. E4.
- Technique record → step costs (cost table), group learning
  requirements. Source-derived.
- Scene program (`0xC31313`) → 73 art pieces (`0xFE0000`).
  E4 (unpacked, 34,175 bytes).

No native schema or content-identity mechanism is decided here;
resolution mechanisms above are the original representation's.
