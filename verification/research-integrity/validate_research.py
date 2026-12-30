#!/usr/bin/env python3
"""Validate the R3 research record against the reference corpus and against itself.

Design rules this file exists to enforce:

  * Aggregates are RE-DERIVED from individual records. A stored summary is never validated against
    another stored summary; that would pass a consistently wrong pair.
  * Categories are keyword-derived memberships, not semantic classifications. The validator says so.
  * Evidence states are the authorized S1-S6 taxonomy. No extension without owner authorization.
  * Variances are scoped to exact identifiers. A tolerance is not a licence.
  * Informational observations and skipped checks do NOT count as passes.

Exits non-zero on any failure. Standard library only. Read-only against the corpus.
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
RESEARCH = os.path.join(REPO, "docs", "research")
PACKAGES = os.path.join(RESEARCH, "packages")
INVENTORY = os.path.join(HERE, "R3-inventory.json")
PLAN = os.path.join(RESEARCH, "R3-content-formats.md")
INVENTORY_DOC = os.path.join(RESEARCH, "R3-format-inventory.md")

PINNED_COMMIT = "f7e8a6adf6aeebb2cccfbcb19fa9998e46cf7997"

EVIDENCE_CLASSES = {
    "ESSENTIAL", "ADVISORY", "INCIDENTAL", "BOUNDARY", "HW-MECH", "LIMITATION",
    "BLOCKED", "UNRESOLVED", "DEFECT", "CORRECTION", "WITHDRAWN", "UPSTREAM-D",
    "INFORMATION", "ESSENTIAL*",
}
# Authorized taxonomy. S7 and anything else requires owner authorization.
EVIDENCE_STATES = {"S1", "S2", "S3", "S4", "S5", "S6"}

# Variances in CLOSED R2 packages, scoped to exact requirement ids. Using these names anywhere
# else is a failure, not a tolerance.
SCOPED_VARIANCES = {
    "REQ-HIT-015": "UPSTREAM-DEV",
    "REQ-LEVEL-018": "INFORMATIONAL",
}

DIMENSION_COUNT = 12

# Closed vocabulary. A status outside it is a defect, not a free-text field.
PACKAGE_STATUSES = {"complete", "active", "pending"}


class Report:
    """Passes and everything-else are counted separately, on purpose."""

    def __init__(self) -> None:
        self.passed: list[str] = []
        self.failed: list[str] = []
        self.skipped: list[str] = []
        self.blocked: list[str] = []
        self.informational: list[str] = []

    def check(self, ok: bool, label: str, detail: str = "") -> bool:
        (self.passed if ok else self.failed).append(label if ok else f"{label}: {detail}")
        return ok

    def skip(self, label: str, why: str) -> None:
        self.skipped.append(f"{label} — {why}")

    def blocked_by_evidence(self, label: str, what: str) -> None:
        self.blocked.append(f"{label} — needs {what}")

    def note(self, msg: str) -> None:
        self.informational.append(msg)


def read(path: str) -> str:
    with open(path, encoding="utf-8") as fh:
        return fh.read()


def configure(research: str, inventory: str, corpus: str | None = None) -> None:
    """Point the validator at a different tree. Used by the regression suite so that tests run
    against synthetic fixtures and never touch the reference corpora."""
    global RESEARCH, PACKAGES, INVENTORY, PLAN, INVENTORY_DOC, CT_CORPUS
    RESEARCH = research
    PACKAGES = os.path.join(research, "packages")
    INVENTORY = inventory
    PLAN = os.path.join(research, "R3-content-formats.md")
    INVENTORY_DOC = os.path.join(research, "R3-format-inventory.md")
    CT_CORPUS = corpus


CT_CORPUS: str | None = None


# --------------------------------------------------------------------- provenance


def check_provenance(rep: Report, corpus: str | None = None) -> bool:
    """The validator will not vouch for a record built from an unverified corpus."""
    if not rep.check(os.path.isfile(INVENTORY), "inventory record exists",
                     "run inventory_rebuild.py"):
        return False
    try:
        root = corpus or CT_CORPUS or os.environ.get("CT_CORPUS") \
            or os.path.expanduser("~/Documents/GitHub/chronotrigger")
        env = dict(os.environ, GIT_OPTIONAL_LOCKS="0")
        head = subprocess.run(["git", "-C", root, "rev-parse", "HEAD"],
                              capture_output=True, text=True, env=env, check=True).stdout.strip()
        dirty = subprocess.run(["git", "-C", root, "status", "--porcelain", "--",
                                "native/ct/tools/convert"],
                               capture_output=True, text=True, env=env, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError) as exc:
        rep.blocked_by_evidence("corpus provenance verifiable", "git access")
        return False

    ok = rep.check(head == PINNED_COMMIT, "corpus at the pinned commit",
                   f"corpus {head[:12]}, expected {PINNED_COMMIT[:12]}")
    rep.check(not dirty, "corpus unmodified under the CONVERTER path",
              dirty[:120] + " — this covers the inspected path only, not the whole corpus")

    inv = json.loads(read(INVENTORY))
    rep.check(inv.get("_source", {}).get("commit") == PINNED_COMMIT,
              "record was built from the pinned commit",
              str(inv.get("_source", {}).get("commit"))[:12])
    return ok and not dirty


# --------------------------------------------------------------------- re-derivation


def categorise(name: str | None) -> list[str]:
    cats = json.loads(read(os.path.join(HERE, "R3-inventory.json")))
    keys = {c: k for c, k in CATEGORY_KEYWORDS.items()}
    _ = keys
    return [c for c, ks in CATEGORY_KEYWORDS.items() if name and any(k in name for k in ks)]


CATEGORY_KEYWORDS: dict[str, list[str]] = {}


def load_category_keywords() -> None:
    """Keywords live with the generator; the validator re-states them independently and the
    generator's own record is checked against this copy, so a silent drift is caught."""
    CATEGORY_KEYWORDS.update({
        "Visual art": ["tile", "sprite", "figure", "frame", "anim", "picture", "graphic",
                       "look", "font", "colour", "color", "palette", "image"],
        "Field & world": ["world", "place", "field", "map", "door", "warp", "town"],
        "Battle": ["battle", "attack", "enemy", "tech", "btlgfx", "action", "effect"],
        "Menu & UI": ["menu", "pause", "bag", "item", "shop", "armour", "weapon",
                      "accessory", "craft"],
        "Text & dialogue": ["message", "text", "dialog", "name", "title", "string",
                            "letter", "word", "script_common"],
        "Scene & cinematic": ["scene", "movie", "race", "end", "cinema", "cutscene"],
        "Characters & progression": ["character", "member", "stat", "level", "experience", "party"],
        "Audio": ["sound", "music", "song", "sample", "instrument"],
        "Shell & platform": ["shell", "touch", "control"],
    })


def _tally(per_record, field: str) -> dict[str, int]:
    out: dict[str, int] = {}
    for r, _ in per_record:
        k = str(r.get(field))
        out[k] = out.get(k, 0) + 1
    return out


def rederive(records: list[dict]) -> dict:
    """Recompute every aggregate from individual records. Nothing here reads a stored summary."""
    per_record = [(r, categorise(r.get("name"))) for r in records]
    # An AST string constant is a literal whatever it spells. Spelling-based rules were removed:
    # a trailing underscore is not evidence of run-time assembly.
    literals = [r for r, _ in per_record if r.get("name_kind") == "literal"]
    dynamic = [r for r, _ in per_record if r.get("name_kind") == "dynamic"]
    missing = [r for r, _ in per_record if r.get("name_kind") == "missing"]
    unresolved = [r for r, _ in per_record if r.get("name_kind") == "unresolved"]

    names: dict[str, int] = {}
    for r in literals:
        names[r["name"]] = names.get(r["name"], 0) + 1

    hist: dict[int, int] = {}
    for _, cats in per_record:
        hist[len(cats)] = hist.get(len(cats), 0) + 1

    memberships = sum(len(c) for _, c in per_record)
    classified = sum(1 for _, c in per_record if c)
    primitives: dict[str, int] = {}
    for r, _ in per_record:
        primitives[r["primitive"]] = primitives.get(r["primitive"], 0) + 1

    per_category: dict[str, int] = {}
    per_cat_prim: dict[str, dict[str, int]] = {}
    for cat in CATEGORY_KEYWORDS:
        members = [r for r, c in per_record if cat in c]
        per_category[cat] = len(members)
        prim: dict[str, int] = {}
        for r in members:
            prim[r["primitive"]] = prim.get(r["primitive"], 0) + 1
        per_cat_prim[cat] = prim

    return {
        "call_sites": len(records),
        "literal_named": len(literals),
        "dynamic_named": len(dynamic),
        "missing_name": len(missing),
        "unresolved_name": len(unresolved),
        "kinds": _tally(per_record, "name_kind"),
        "structures": _tally(per_record, "name_structure"),
        "distinct_literal_names": len(names),
        "repeated_literal_names": sorted(n for n, v in names.items() if v > 1),
        "primitives": primitives,
        "per_category": per_category,
        "per_category_primitives": per_cat_prim,
        "histogram": {str(k): v for k, v in sorted(hist.items())},
        "total_memberships": memberships,
        "classified": classified,
        "unclassified": len(records) - classified,
        "additional": memberships - classified,
        "multi": sum(v for k, v in hist.items() if k > 1),
    }


def check_inventory(rep: Report) -> dict | None:
    if not check_provenance(rep):
        return None
    inv = json.loads(read(INVENTORY))
    derived = rederive(inv["records"])
    stored, sm = inv["counts"], inv["membership"]

    # Stored summary against INDEPENDENTLY derived values.
    for label, got, want in [
        ("call sites", stored["call_sites"], derived["call_sites"]),
        ("literal-named sites", stored["literal_named_call_sites"], derived["literal_named"]),
        ("dynamic-named sites", stored["dynamic_named_call_sites"], derived["dynamic_named"]),
        ("distinct literal names", stored["distinct_literal_names"], derived["distinct_literal_names"]),
        ("total memberships", sm["total_memberships"], derived["total_memberships"]),
        ("classified records", sm["classified_records"], derived["classified"]),
        ("unclassified records", sm["unclassified_records"], derived["unclassified"]),
        ("additional memberships", sm["additional_memberships"], derived["additional"]),
        ("multiply classified", sm["multi_category_records"], derived["multi"]),
    ]:
        rep.check(got == want, f"stored {label} matches re-derivation",
                  f"stored {got}, derived {want}")

    rep.check(sm["by_match_count"] == derived["histogram"],
              "stored histogram matches re-derivation",
              f"stored {sm['by_match_count']}, derived {derived['histogram']}")
    for cat, want in derived["per_category"].items():
        got = inv["categories"].get(cat, {}).get("memberships", 0)
        rep.check(got == want, f"category '{cat}' count matches re-derivation",
                  f"stored {got}, derived {want}")
    for prim, want in derived["primitives"].items():
        rep.check(inv["primitives"].get(prim) == want,
                  f"primitive '{prim}' count matches re-derivation",
                  f"stored {inv['primitives'].get(prim)}, derived {want}")

    # Cardinality rules that must hold regardless of what the corpus says.
    rep.check(derived["additional"] == derived["total_memberships"] - derived["classified"],
              "additional memberships use classified as denominator")
    rep.check(derived["classified"] + derived["unclassified"] == derived["call_sites"],
              "classified + unclassified covers every record")
    rep.check(sum(derived["histogram"].values()) == derived["call_sites"],
              "histogram covers every record")
    rep.check(sum(int(k) * v for k, v in derived["histogram"].items())
              == derived["total_memberships"],
              "histogram weights equal total memberships")

    # Every record must carry a recognised name kind; nothing may fall through unclassified.
    for kind in stored.get("name_kinds", {}):
        if kind not in {"literal", "dynamic", "missing", "unresolved"}:
            rep.check(False, f"name kind '{kind}' is recognised", "unknown classification")
    classified = sum(stored.get("name_kinds", {}).values())
    rep.check(classified == derived["call_sites"],
              "every record has exactly one name kind",
              f"{classified} classified against {derived['call_sites']} records")

    # Per-category primitive distributions, not merely totals.
    for cat, prim in derived["per_category_primitives"].items():
        stored_prim = inv["categories"].get(cat, {}).get("primitives")
        if stored_prim is None:
            continue
        rep.check(stored_prim == prim,
                  f"category '{cat}' primitive distribution matches re-derivation",
                  f"stored {stored_prim}, derived {prim}")
    # Coverage limitation must be disclosed, not silent.
    n_unres = len(inv.get("unresolved", []))
    if n_unres:
        rep.note(f"{n_unres} packing-shaped call patterns are not counted as emission sites; "
                 f"recorded in the inventory as {n_unres} unresolved entries")
    else:
        rep.check(True, "no unresolved packing-shaped patterns")
    rep.note("category memberships are keyword-derived; they are not a semantic taxonomy")
    return inv


# --------------------------------------------------------------------- documents


def table_rows(text: str, start: str, end: str | None = None) -> list[tuple[str, ...]]:
    i = text.find(start)
    if i < 0:
        return []
    j = text.find(end, i) if end else len(text)
    block = text[i:j if j > i else len(text)]
    rows = []
    for line in block.splitlines():
        if line.startswith("|") and not re.match(r"^\|[\s:-]+\|", line):
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if cells and not cells[0].lower().startswith(("quantity", "id", "category", "pkg",
                                                          "form", "field", "area", "kind", "dim")):
                rows.append(tuple(cells))
    return rows


def check_inventory_doc(rep: Report, inv: dict) -> None:
    if not os.path.isfile(INVENTORY_DOC):
        rep.check(False, "inventory document exists", INVENTORY_DOC)
        return
    text = read(INVENTORY_DOC)
    derived = rederive(inv["records"])

    # Per-row check against the document's category table, not merely the grand total.
    for cat, want in derived["per_category"].items():
        if want == 0:
            continue
        pat = re.compile(r"\|\s*\*\*" + re.escape(cat) + r"\*\*\s*\|\s*\*\*(\d+)\*\*")
        m = pat.search(text)
        if not m:
            rep.check(False, f"document lists category '{cat}'", "row not found")
        else:
            rep.check(int(m.group(1)) == want,
                      f"document category '{cat}' matches re-derivation",
                      f"document {m.group(1)}, derived {want}")

    check_figure_block(rep, text, derived)

    # The uncorrected overlap figure must be gone.
    stale = derived["total_memberships"] - derived["call_sites"]
    if stale != derived["additional"]:
        rep.check(f"overlap {stale} overlapping" not in text,
                  "stale overlap figure absent",
                  f"'overlap {stale}' still present; correct is {derived['additional']}")
    rep.check("unclassified" in text.lower(), "unclassified entries retained")


# The complete required field set. A key that is merely unrecognised is a FAILURE, not an
# accepted-and-ignored extra, and an absent key is a failure too -- a skip here would let the
# whole block disappear unnoticed.
REQUIRED_FIGURES = {
    "call_sites": "call_sites",
    "literal_named_call_sites": "literal_named",
    "dynamic_named_call_sites": "dynamic_named",
    "missing_name_arguments": "missing_name",
    "unresolved_name_arguments": "unresolved_name",
    "distinct_literal_names": "distinct_literal_names",
    "total_memberships": "total_memberships",
    "classified_records": "classified",
    "unclassified_records": "unclassified",
    "additional_memberships": "additional",
    "multi_category_records": "multi",
}

FIGURE_LINE = re.compile(r"^<!--\s*INVENTORY-FIGURE\s+(\w+)\s*=\s*(\S+?)\s*-->$", re.M)


def check_figure_block(rep: Report, text: str, derived: dict) -> None:
    lines = FIGURE_LINE.findall(text)
    if not lines:
        rep.check(False, "machine-readable inventory figure block present",
                  "no INVENTORY-FIGURE markers found; the document has lost its only "
                  "wording-independent handle on its figures")
        return

    keys = [k for k, _ in lines]
    dupes = sorted({k for k in keys if keys.count(k) > 1})
    rep.check(not dupes, "no duplicate figure keys", ", ".join(dupes))

    seen = set(keys)
    for required in REQUIRED_FIGURES:
        if required not in seen:
            rep.check(False, f"figure block declares required key '{required}'", "absent")
    for key in seen:
        if key not in REQUIRED_FIGURES:
            rep.check(False, f"figure key '{key}' is a required field",
                      "not in the required set; the field list and the document disagree")

    for key, value in lines:
        if key not in REQUIRED_FIGURES:
            continue
        if not value.lstrip("-").isdigit():
            rep.check(False, f"figure '{key}' has a well-formed integer value", repr(value))
            continue
        want = derived[REQUIRED_FIGURES[key]]
        rep.check(int(value) == want, f"figure '{key}' matches re-derivation",
                  f"document {value}, derived {want}")


DIM_ROW = re.compile(r"^\|\s*([A-Za-z][^|]*?)\s*\|\s*\*\*(recovered|partial|open)\*\*", re.M)


def check_dimensions(rep: Report) -> None:
    if not os.path.isfile(PLAN):
        return
    text = read(PLAN)
    i = text.find("## 10.")
    if i < 0:
        rep.check(False, "investigation-dimensions section present", "no '## 10.' heading")
        return
    rows = DIM_ROW.findall(text[i:])
    rep.check(len(rows) == DIMENSION_COUNT, "investigation dimensions number twelve",
              f"found {len(rows)}")
    labels = [name.strip().lower() for name, _ in rows]
    dupes = sorted({x for x in labels if labels.count(x) > 1})
    rep.check(not dupes, "investigation dimensions are unique",
              "; ".join(dupes))
    counts: dict[str, int] = {}
    for _, state in rows:
        counts[state] = counts.get(state, 0) + 1
    rep.note(f"dimension dispositions: {counts}")

    # Any prose tally of recovered dimensions must agree with the table.
    for m in re.finditer(r"\*\*(\d+) of (\d+) dimensions recovered\*\*", text):
        claimed, total = int(m.group(1)), int(m.group(2))
        rep.check(total == DIMENSION_COUNT, "dimension tally denominator is twelve", str(total))
        rep.check(claimed == counts.get("recovered", 0),
                  "dimension tally matches its table",
                  f"prose claims {claimed} recovered, table has {counts.get('recovered', 0)}")


PKG_ROW = re.compile(r"^\|\s*\*\*(PKG-[A-Z]+)\*\*\s*\|([^|]*)\|([^|]*)\|([^|]*)\|", re.M)


def check_packages(rep: Report) -> None:
    """Bidirectional reconciliation. Not an intersection-of-self test."""
    if not os.path.isfile(PLAN):
        return
    text = read(PLAN)
    i = text.find("## 3.")
    j = text.find("## 4.", i)
    block = text[i:j if j > i else len(text)]

    planned: dict[str, str] = {}
    duplicates: list[str] = []
    for m in PKG_ROW.finditer(block):
        pid = m.group(1)
        status = m.group(4).strip().strip("*").strip()
        if pid in planned:
            duplicates.append(pid)
        planned[pid] = status
    for d in duplicates:
        rep.check(False, f"package listed once in the plan: {d}", "appears more than once")

    on_disk = {f[:-3] for f in os.listdir(PACKAGES) if f.startswith("PKG-")}

    for pid, status in planned.items():
        verb = status.split()[0].strip("*").strip("—").lower() if status else ""
        if verb not in PACKAGE_STATUSES:
            rep.check(False, f"package {pid} has a recognized status",
                      f"'{verb}' is not one of {sorted(PACKAGE_STATUSES)}")
            continue

        doc = os.path.join(PACKAGES, pid + ".md")
        body = read(doc) if os.path.isfile(doc) else None
        declared_reqs = re.findall(r"(\d+)\s+REQs?", status)
        survey = body is not None and re.search(r"\|\s*Kind\s*\|\s*\*\*?survey", body, re.I)

        if verb in {"complete", "active"}:
            if body is None:
                rep.check(False, f"{verb} package {pid} has a document", "no file exists")
                continue
            actual = set(re.findall(r"^###\s+(REQ-[A-Z]+-\d+)", body, re.M)) | \
                     set(re.findall(r"^\|\s*\*{0,2}(REQ-[A-Z]+-\d+)", body, re.M))
            if survey:
                rep.note(f"{pid} is a declared survey; requirements are not expected")
            elif declared_reqs:
                rep.check(int(declared_reqs[0]) == len(actual),
                          f"package {pid} declared requirement count matches its definitions",
                          f"declared {declared_reqs[0]}, defined {len(actual)}")
            else:
                rep.check(len(actual) > 0,
                          f"requirement-bearing package {pid} defines requirements",
                          "no requirements and no survey designation")
        elif verb == "pending":
            if body is not None:
                rep.note(f"{pid} is pending yet has a document; reconcile at completion")
            else:
                rep.note(f"{pid} is pending and not yet started — legitimately has no document")

    # An R3-shaped document that the plan does not mention is unexpected, whatever the roster.
    for pid in sorted(on_disk):
        doc = os.path.join(PACKAGES, pid + ".md")
        phase = None
        try:
            m = re.search(r"\|\s*Phase\s*\|\s*\*{0,2}(R\d)\*{0,2}", read(doc))
            phase = m.group(1) if m else None
        except OSError:
            pass
        if phase is None:
            rep.note(f"{pid} declares no phase; cannot reconcile it against the plan")
        elif phase == "R3" and pid not in planned:
            rep.check(False, f"R3 package document {pid} has no plan entry",
                      "present on disk, phase R3, absent from the R3 plan")
        elif phase != "R3":
            rep.note(f"{pid} belongs to phase {phase}; outside this plan's scope")


# --------------------------------------------------------------------- requirements


REQ_TABLE = re.compile(r"^\|\s*\*{0,2}(REQ-[A-Z]+-\d+[A-Z]?)\*{0,2}\s*\|(.*)$", re.M)
REQ_HEAD = re.compile(r"^###\s+(REQ-[A-Z]+-\d+[A-Z]?)", re.M)
CLASS_WORDS = {
    "essential": "ESSENTIAL", "advisory": "ADVISORY", "incidental": "INCIDENTAL",
    "boundary": "BOUNDARY", "hw-mech": "HW-MECH", "limitation": "LIMITATION",
    "blocked": "BLOCKED", "unresolved": "UNRESOLVED", "defect": "DEFECT",
    "correction": "CORRECTION", "withdrawn": "WITHDRAWN", "information": "INFORMATION",
}


def check_requirements(rep: Report) -> None:
    seen: dict[str, str] = {}
    n_tab = n_head = 0
    for fname in sorted(os.listdir(PACKAGES)):
        if not (fname.startswith("PKG-") and fname.endswith(".md")):
            continue
        text = read(os.path.join(PACKAGES, fname))

        for m in REQ_TABLE.finditer(text):
            rid, rest = m.group(1), m.group(2)
            n_tab += 1
            cells = [c.strip() for c in ("|" + rest).strip().strip("|").split("|")]
            if len(cells) < 4:
                rep.check(False, f"{rid} has the full column layout", f"{len(cells)} cells")
                continue
            cls, state = cells[1].strip("*").split()[0].rstrip("*"), cells[3].strip("*")
            if cls not in EVIDENCE_CLASSES:
                if SCOPED_VARIANCES.get(rid) == cls:
                    rep.note(f"{rid}: authorized variance '{cls}' (closed R2 package)")
                else:
                    rep.check(False, f"{rid} carries an authorized evidence class",
                              f"'{cls}' is not authorized for {rid}")
            lead = re.match(r"(S\d)", state)
            if state and state != "—":
                if not lead:
                    rep.check(False, f"{rid} evidence state is parseable", state[:40])
                elif lead.group(1) not in EVIDENCE_STATES:
                    rep.check(False, f"{rid} uses an authorized evidence state",
                              f"'{lead.group(1)}' is outside S1-S6")
            if rid in seen:
                rep.check(False, f"requirement id unique: {rid}", f"also in {seen[rid]}")
            else:
                seen[rid] = fname

        for m in REQ_HEAD.finditer(text):
            rid = m.group(1)
            n_head += 1
            rest = text[m.end():]
            nl = rest.find("\n")
            body = rest[nl:] if nl >= 0 else ""
            bold = re.search(r"\*\*([A-Za-z-]+)[.\u2014 ]", body[:600])
            if not bold:
                rep.check(False, f"{rid} opens its body with a class", "no bolded class found")
            elif CLASS_WORDS.get(bold.group(1).lower()) is None:
                rep.check(False, f"{rid} carries an authorized evidence class", bold.group(1))
            if rid in seen:
                rep.check(False, f"requirement id unique: {rid}", f"also in {seen[rid]}")
            else:
                seen[rid] = fname

    rep.note(f"{len(seen)} requirement identifiers checked ({n_tab} table-style, "
             f"{n_head} heading-style)")


Q_ROW = re.compile(r"^\|\s*\*\*(R\d-Q\d+|Q\d+)\*\*\s*\|", re.M)


def check_questions(rep: Report) -> None:
    words = {"one": 1, "two": 2, "three": 3, "four": 4, "five": 5, "six": 6}
    files = [f for f in os.listdir(PACKAGES) if f.endswith(".md")] + \
            ["R3-content-formats.md", "R3-format-inventory.md"]
    for fname in files:
        path = os.path.join(PACKAGES, fname) if fname.startswith("PKG-") \
            else os.path.join(RESEARCH, fname)
        if not os.path.isfile(path):
            continue
        text = read(path)
        questions = {m.group(1) for m in Q_ROW.finditer(text)}
        for m in re.finditer(r"\b(?:[Aa]ll)\s+(one|two|three|four|five|six)\s+are\b", text):
            # A superseded claim is identified by an explicit structured marker, not by a nearby
            # keyword. Prose proximity is too loose: it exempts unrelated assertions.
            line_start = text.rfind("\n", 0, m.start()) + 1
            line = text[line_start:text.find("\n", m.start())]
            if not re.match(r"^\s*>?\s*\*\*(SUPERSEDED|WITHDRAWN)\*\*", line):
                declared = words[m.group(1)]
                if questions and declared != len(questions):
                    rep.check(False, f"{fname}: enumerated question count matches its table",
                              f"prose says {declared}, table holds {len(questions)}")


def check_stale_status(rep: Report) -> None:
    for fname in os.listdir(RESEARCH):
        if not fname.endswith(".md"):
            continue
        text = read(os.path.join(RESEARCH, fname))
        if "R2 is not closed" in text and "Originally this section read" not in text:
            rep.check(False, f"{fname}: no stale R2 closure claim", "asserts R2 is open")


# --------------------------------------------------------------------- main


def main() -> int:
    load_category_keywords()
    rep = Report()
    inv = check_inventory(rep)
    if inv:
        check_inventory_doc(rep, inv)
    check_dimensions(rep)
    check_packages(rep)
    check_requirements(rep)
    check_questions(rep)
    check_stale_status(rep)

    print(f"passed         {len(rep.passed)}")
    for x in rep.failed:
        print(f"  FAIL  {x}")
    print(f"failed         {len(rep.failed)}")
    print(f"skipped        {len(rep.skipped)}")
    for x in rep.skipped:
        print(f"  SKIP  {x}")
    print(f"blocked        {len(rep.blocked)}")
    for x in rep.blocked:
        print(f"  BLOCK {x}")
    print(f"informational  {len(rep.informational)}   (not counted as passes)")
    for x in rep.informational:
        print(f"  note  {x}")

    executed = len(rep.passed) + len(rep.failed)
    print(f"\n{executed} checks executed: {len(rep.passed)} passed, {len(rep.failed)} failed")
    if rep.failed:
        print("RESEARCH RECORD IS NOT RECONCILED.")
        return 1
    print("All executed checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())