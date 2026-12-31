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

PINNED_COMMIT = "21d4d3d294a559fdac7b7f01661db0d1b462fdd7"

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


# --------------------------------------------------------------------- R4 records

R4_DOCS = {
    "owner": "R4-owner-decisions.md",
    "adr": "R4-ADR-register.md",
    "architecture": "R4-architecture-research.md",
    "carry": "R4-carry-forward-resolution.md",
    "closure": "R4-closure-audit.md",
}
R4_REQ_IDS = {f"REQ-R4-{n:03d}" for n in range(1, 43)}
R4_ADR_IDS = {f"ADR-R4-{n:03d}" for n in range(1, 15)}
R4_GROUPS = {
    "D1": {"ADR-R4-001", "ADR-R4-002", "ADR-R4-003"},
    "D2": {"ADR-R4-004", "ADR-R4-005", "ADR-R4-006", "ADR-R4-007"},
    "D3": {"ADR-R4-008", "ADR-R4-009", "ADR-R4-010"},
    "D4": {"ADR-R4-011", "ADR-R4-012", "ADR-R4-013"},
    "D5": {"ADR-R4-014"},
}
R4_SUBDECISIONS = {
    "D1.1", "D1.2", "D1.3",
    "D2.1", "D2.2", "D2.3", "D2.4",
    "D3.1", "D3.2", "D3.3",
    "D4.1", "D4.2", "D4.3",
    "D5.1",
}
R4_DISPOSITIONS = {"resolved", "partial", "dispositioned", "closed", "blocked"}
R4_REQUIRED_ADR_FIELDS = (
    "Status", "Decision subject", "Relevant requirements", "Supporting evidence",
    "Constraints", "Candidate approaches and comparison", "Compatibility consequences",
    "Modding consequences", "Verification consequences", "Outstanding assumptions",
    "Owner authorization status",
)


def _between(text: str, start: str, end: str | None = None) -> str:
    i = text.find(start)
    if i < 0:
        return ""
    j = text.find(end, i + len(start)) if end else -1
    return text[i:j if j > i else len(text)]


def _table_rows(block: str) -> list[list[str]]:
    rows: list[list[str]] = []
    for line in block.splitlines():
        s = line.strip()
        if not s.startswith("|"):
            continue
        if re.match(r"^\|[\s:\-|]+\|$", s):
            continue
        rows.append([c.strip() for c in s.strip("|").split("|")])
    return rows


def _table_after_header(text: str, header_matches) -> list[list[str]]:
    lines = text.splitlines()
    for idx, line in enumerate(lines):
        s = line.strip()
        if not s.startswith("|"):
            continue
        cells = [c.strip() for c in s.strip("|").split("|")]
        if not header_matches(cells):
            continue
        out: list[list[str]] = []
        k = idx + 1
        while k < len(lines) and lines[k].strip().startswith("|"):
            row = lines[k].strip()
            if not re.match(r"^\|[\s:\-|]+\|$", row):
                out.append([c.strip() for c in row.strip("|").split("|")])
            k += 1
        return out
    return []


def check_r4_records(rep: Report) -> None:
    """Narrow internal-consistency checks for the R4 owner-review records.

    Skips cleanly for research trees that predate R4, so the R3 fixtures keep working. These
    checks validate structure and cross-record consistency, not the truth or quality of prose.
    """
    paths = {key: os.path.join(RESEARCH, fname) for key, fname in R4_DOCS.items()}
    missing = [fname for key, fname in R4_DOCS.items() if not os.path.isfile(paths[key])]
    if len(missing) == len(R4_DOCS):
        rep.skip("R4 review records", "no R4 review documents present in this research tree")
        return
    if not rep.check(not missing, "all R4 review documents exist", ", ".join(missing)):
        return
    texts = {key: read(path) for key, path in paths.items()}

    # --- 42 requirements: definitions, uniqueness, classes, reference resolution
    arch_req = _between(texts["architecture"], "## 3.", "## 4.")
    req_rows: list[tuple[str, str]] = []
    for cells in _table_rows(arch_req):
        if len(cells) >= 2 and re.fullmatch(r"REQ-R4-\d+", cells[0].strip("* ")):
            req_rows.append((cells[0].strip("* "), cells[1].strip("* ")))
    req_ids = [rid for rid, _ in req_rows]
    rep.check(len(req_rows) == 42, "architecture defines 42 R4 requirements", f"found {len(req_rows)}")
    dupes = sorted({rid for rid in req_ids if req_ids.count(rid) > 1})
    rep.check(not dupes, "R4 requirement IDs are unique in the architecture table", ", ".join(dupes))
    missing_ids = sorted(R4_REQ_IDS - set(req_ids))
    extra_ids = sorted(set(req_ids) - R4_REQ_IDS)
    rep.check(not missing_ids and not extra_ids, "architecture requirement IDs are REQ-R4-001…042",
              f"missing {missing_ids}, extra {extra_ids}")
    for rid, cls in req_rows:
        rep.check(cls in {"ESS", "BND", "ADV"}, f"{rid} carries one of ESS/BND/ADV", repr(cls))

    definitions: dict[str, list[str]] = {}
    for fname in sorted(os.listdir(RESEARCH)):
        if not fname.endswith(".md"):
            continue
        txt = read(os.path.join(RESEARCH, fname))
        for pat in (r"(?m)^\|\s*\*{0,2}(REQ-R4-\d+)\*{0,2}\s*\|",
                    r"(?m)^#{2,4}\s+(REQ-R4-\d+)\b"):
            for m in re.finditer(pat, txt):
                definitions.setdefault(m.group(1), []).append(fname)
    duplicate_defs = sorted(rid for rid, files in definitions.items() if len(files) > 1)
    rep.check(not duplicate_defs, "R4 requirement definitions are unique across research documents",
              ", ".join(duplicate_defs))
    rep.check(set(definitions) == R4_REQ_IDS,
              "research documents define exactly the 42 R4 requirements",
              f"defined {len(definitions)}, missing {sorted(R4_REQ_IDS - set(definitions))}, "
              f"extra {sorted(set(definitions) - R4_REQ_IDS)}")
    bad_req_refs: set[str] = set()
    for key in R4_DOCS:
        for m in re.finditer(r"REQ-R4-\d+", texts[key]):
            if m.group(0) not in R4_REQ_IDS:
                bad_req_refs.add(m.group(0))
    rep.check(not bad_req_refs, "every REQ-R4 reference resolves to a defined requirement",
              ", ".join(sorted(bad_req_refs)))

    # --- 14 ADRs: identifiers, required fields, status and requirement references
    adr_sec = _between(texts["adr"], "## 1.", "## 2.")
    parts = re.split(r"(?m)^### (ADR-R4-\d+)[^\n]*\n", adr_sec)
    adr_ids = parts[1::2]
    adr_pairs = [(parts[i], parts[i + 1]) for i in range(1, len(parts), 2)]
    rep.check(len(adr_ids) == 14, "ADR register defines 14 ADRs", f"found {len(adr_ids)}")
    dupes = sorted({aid for aid in adr_ids if adr_ids.count(aid) > 1})
    rep.check(not dupes, "R4 ADR identifiers are unique", ", ".join(dupes))
    rep.check(set(adr_ids) == R4_ADR_IDS, "ADR identifiers are ADR-R4-001…014",
              f"missing {sorted(R4_ADR_IDS - set(adr_ids))}, extra {sorted(set(adr_ids) - R4_ADR_IDS)}")
    heading_adrs: list[str] = []
    for key in R4_DOCS:
        heading_adrs += re.findall(r"(?m)^#{2,4}\s+(ADR-R4-\d+)\b", texts[key])
    rep.check(len(heading_adrs) == 14 and set(heading_adrs) == R4_ADR_IDS,
              "ADR headings are unique across R4 documents",
              f"found {len(heading_adrs)} headings")
    adr_status_text: dict[str, str] = {}
    for aid, body in adr_pairs:
        labels = [m.group(1).strip()
                  for m in re.finditer(r"(?m)^-\s*\*\*([^*]+?):\*\*", body)]
        missing_fields = [f for f in R4_REQUIRED_ADR_FIELDS if f not in labels]
        rep.check(not missing_fields, f"{aid} has all required fields", ", ".join(missing_fields))
        rep.check(any(label.startswith("Recommendation") for label in labels),
                  f"{aid} has a recommendation field", "no Recommendation field")
        reqs = re.findall(r"REQ-R4-\d+", body)
        rep.check(any(rid in R4_REQ_IDS for rid in reqs),
                  f"{aid} references at least one R4 requirement", "no valid REQ-R4 reference")
        sm = re.search(r"(?m)^-\s*\*\*Status:\*\*\s*(.+)$", body)
        adr_status_text[aid] = sm.group(1).strip() if sm else ""

    bad_adr_refs: set[str] = set()
    for key in R4_DOCS:
        for m in re.finditer(r"ADR-R4-\d+", texts[key]):
            if m.group(0) not in R4_ADR_IDS:
                bad_adr_refs.add(m.group(0))
    rep.check(not bad_adr_refs, "every ADR-R4 reference resolves to a defined ADR",
              ", ".join(sorted(bad_adr_refs)))

    # --- decision-group membership agrees across register, owner status table and ADR status
    grp_sec = _between(texts["adr"], "## 2.", "## 3.")
    group_rows: list[tuple[str, list[str]]] = []
    for cells in _table_rows(grp_sec):
        if len(cells) >= 2:
            m = re.match(r"^\*{0,2}(D[1-5])\b", cells[0])
            if m:
                group_rows.append((m.group(1), re.findall(r"ADR-R4-\d{3}", cells[1])))
    flat = [aid for _, ids in group_rows for aid in ids]
    rep.check(len(group_rows) == 5 and {g for g, _ in group_rows} == set(R4_GROUPS),
              "ADR register lists all five decision groups",
              f"found {sorted(g for g, _ in group_rows)}")
    rep.check(len(flat) == len(set(flat)), "each ADR appears once in the decision-group table",
              ", ".join(sorted({aid for aid in flat if flat.count(aid) > 1})))
    rep.check(set(flat) == R4_ADR_IDS, "decision-group table covers all 14 ADRs",
              f"missing {sorted(R4_ADR_IDS - set(flat))}, extra {sorted(set(flat) - R4_ADR_IDS)}")
    reg_groups = {g: set(ids) for g, ids in group_rows}
    for g, want in R4_GROUPS.items():
        rep.check(reg_groups.get(g) == want, f"register group {g} membership preserved",
                  f"found {sorted(reg_groups.get(g, set()))}")

    status_rows: list[tuple[str, str, str, str]] = []
    for cells in _table_rows(texts["owner"]):
        if len(cells) >= 4 and re.fullmatch(r"ADR-R4-\d{3}", cells[0].strip("* ")):
            status_rows.append((cells[0].strip("* "), cells[1].strip(),
                                cells[2].strip("* ").strip(), cells[3].strip()))
    s_ids = [r[0] for r in status_rows]
    rep.check(len(status_rows) == 14, "owner status register has 14 rows", f"found {len(status_rows)}")
    rep.check(len(s_ids) == len(set(s_ids)), "owner status register ADR IDs are unique",
              ", ".join(sorted({x for x in s_ids if s_ids.count(x) > 1})))
    rep.check(set(s_ids) == R4_ADR_IDS, "owner status register covers ADR-R4-001…014",
              f"missing {sorted(R4_ADR_IDS - set(s_ids))}, extra {sorted(set(s_ids) - R4_ADR_IDS)}")
    for aid, group, status, decision in status_rows:
        reg_grp = next((g for g, ids in reg_groups.items() if aid in ids), None)
        rep.check(group == reg_grp, f"{aid} group matches the decision-group table",
                  f"status {group}, register {reg_grp}")
        low = status.lower()
        st = adr_status_text.get(aid, "")
        if low == "pending owner review":
            rep.check("Proposed — pending owner authorization" in st,
                      f"{aid} is marked proposed while pending", st[:100])
        elif low.startswith("accepted"):
            rep.check("Accepted — owner authorized" in st,
                      f"{aid} is marked accepted after owner decision", st[:100])
            rep.check(decision not in ("", "—", "-"),
                      f"{aid} accepted status records the owner decision", "empty decision")
        else:
            rep.check(False, f"{aid} has a recognized owner status", repr(status))
        gm = re.search(r"\(Group (D[1-5])\)", st)
        rep.check(bool(gm) and gm.group(1) == group,
                  f"{aid} ADR status names its decision group", st[:100])

    group_heads = re.findall(r"(?m)^##\s+(D[1-5])\s+—", texts["owner"])
    rep.check(len(group_heads) == 5 and set(group_heads) == set(R4_GROUPS),
              "owner decision brief has D1–D5 group headings", f"found {group_heads}")
    sub_heads = re.findall(r"(?m)^###\s+(D[1-5]\.\d+)\s+—", texts["owner"])
    rep.check(len(sub_heads) == len(set(sub_heads)), "owner sub-decision headings are unique",
              ", ".join(sorted({x for x in sub_heads if sub_heads.count(x) > 1})))
    rep.check(set(sub_heads) == R4_SUBDECISIONS,
              "owner decision brief has all expected sub-decision headings",
              f"missing {sorted(R4_SUBDECISIONS - set(sub_heads))}, "
              f"extra {sorted(set(sub_heads) - R4_SUBDECISIONS)}")

    # --- carry-forward dispositions: IDs match R3 register, counts match summary
    r3_path = os.path.join(RESEARCH, "R3-CARRY-FORWARD.md")
    if not rep.check(os.path.isfile(r3_path), "R3 carry-forward register exists", r3_path):
        return
    r3_rows = _table_after_header(read(r3_path),
                                  lambda c: len(c) >= 2 and c[0] == "ID" and c[1] == "Origin")
    r3_ids = [c[0] for c in r3_rows]
    rep.check(len(r3_ids) == 18, "R3 carry-forward register has 18 rows", f"found {len(r3_ids)}")
    rep.check(len(r3_ids) == len(set(r3_ids)), "R3 carry-forward row identifiers are unique",
              ", ".join(sorted({x for x in r3_ids if r3_ids.count(x) > 1})))

    cf21 = _between(texts["carry"], "### 2.1", "### 2.2")
    cf_rows = [(cells[0], cells[1]) for cells in _table_rows(cf21)
               if len(cells) >= 2 and cells[0] != "Row"]
    cf_ids = [rid for rid, _ in cf_rows]
    rep.check(len(cf_rows) == 18, "carry-forward disposition register has 18 rows",
              f"found {len(cf_rows)}")
    rep.check(len(cf_ids) == len(set(cf_ids)), "carry-forward disposition row IDs are unique",
              ", ".join(sorted({x for x in cf_ids if cf_ids.count(x) > 1})))
    rep.check(set(cf_ids) == set(r3_ids), "carry-forward row IDs match the R3 register",
              f"missing {sorted(set(r3_ids) - set(cf_ids))}, extra {sorted(set(cf_ids) - set(r3_ids))}")
    derived: dict[str, int] = {}
    for rid, disp in cf_rows:
        rep.check(disp in R4_DISPOSITIONS, f"carry-forward {rid} has an allowed disposition", repr(disp))
        derived[disp] = derived.get(disp, 0) + 1

    cf22 = _between(texts["carry"], "### 2.2", "## 3.")
    summary: dict[str, int] = {}
    total_row: int | None = None
    for cells in _table_rows(cf22):
        if len(cells) < 2 or cells[0] == "Disposition":
            continue
        label = cells[0].strip("* ").strip()
        raw = cells[1].strip("* ").strip()
        if not re.fullmatch(r"-?\d+", raw):
            rep.check(False, f"carry-forward summary '{label}' has an integer count", repr(raw))
            continue
        if label.lower() == "total":
            total_row = int(raw)
        else:
            summary[label] = int(raw)
    for disp in sorted(R4_DISPOSITIONS):
        rep.check(disp in summary, f"carry-forward summary lists disposition '{disp}'", "absent")
        rep.check(summary.get(disp) == derived.get(disp, 0),
                  f"carry-forward count '{disp}' matches disposition rows",
                  f"summary {summary.get(disp)}, rows {derived.get(disp, 0)}")
    unknown_disp = sorted(set(summary) - R4_DISPOSITIONS)
    rep.check(not unknown_disp, "carry-forward summary has no unknown dispositions",
              ", ".join(unknown_disp))
    rep.check(total_row == len(cf_rows), "carry-forward summary total matches row count",
              f"summary {total_row}, rows {len(cf_rows)}")

    # --- architecture coverage table and closure audit domain summary
    cov = _between(texts["architecture"], "## 16.")
    cov_rows: list[tuple[str, str]] = []
    for cells in _table_rows(cov):
        if len(cells) >= 3:
            m = re.match(r"^([A-K])\b", cells[0])
            if m:
                cov_rows.append((m.group(1), cells[2]))
    cov_doms = [d for d, _ in cov_rows]
    rep.check(set(cov_doms) == set("ABCDEFGHIJK"), "R4 coverage table covers domains A–K",
              f"found {sorted(set(cov_doms))}")
    rep.check(len(cov_doms) == len(set(cov_doms)),
              "R4 coverage table has one row per domain",
              ", ".join(sorted({x for x in cov_doms if cov_doms.count(x) > 1})))
    covered_adrs: set[str] = set()
    bad_cov: set[str] = set()
    for _, cell in cov_rows:
        for m in re.finditer(r"ADR-R4-(\d{3})|(?<![\d-])(\d{3})(?!\d)", cell):
            aid = f"ADR-R4-{m.group(1) or m.group(2)}"
            (covered_adrs if aid in R4_ADR_IDS else bad_cov).add(aid)
    rep.check(not bad_cov, "coverage table references only defined ADRs", ", ".join(sorted(bad_cov)))
    missing_cov = sorted(R4_ADR_IDS - covered_adrs)
    rep.check(not missing_cov, "coverage table includes every ADR", ", ".join(missing_cov))

    cl_sec = _between(texts["closure"], "## 2.", "## 3.")
    cl_doms: list[str] = []
    for cells in _table_rows(cl_sec):
        if cells:
            m = re.match(r"^([A-K])\b", cells[0])
            if m:
                cl_doms.append(m.group(1))
    rep.check(set(cl_doms) == set("ABCDEFGHIJK"), "closure audit domain table covers A–K",
              f"found {sorted(set(cl_doms))}")
    rep.check(len(cl_doms) == len(set(cl_doms)),
              "closure audit domain table has one row per domain",
              ", ".join(sorted({x for x in cl_doms if cl_doms.count(x) > 1})))
    rep.check("CONDITIONAL PASS" in texts["closure"],
              "closure audit states CONDITIONAL PASS", "disposition text absent")


# --------------------------------------------------------------------- R5 records

R5_DOCS = {
    "research": "R5-research.md",
    "adr": "R5-ADR-register.md",
    "owner": "R5-owner-decisions.md",
    "closure": "R5-closure-audit.md",
}
R5_REQ_IDS = {f"REQ-R5-{n:03d}" for n in range(1, 49)}
R5_ADR_IDS = {f"ADR-R5-{n:03d}" for n in range(1, 17)}
R5_GROUPS = {
    "D1": {"ADR-R5-001", "ADR-R5-002", "ADR-R5-003", "ADR-R5-004"},
    "D2": {"ADR-R5-005", "ADR-R5-006", "ADR-R5-007"},
    "D3": {"ADR-R5-008", "ADR-R5-009", "ADR-R5-010", "ADR-R5-011"},
    "D4": {"ADR-R5-012", "ADR-R5-013", "ADR-R5-014", "ADR-R5-015"},
    "D5": {"ADR-R5-016"},
}
R5_SUBDECISIONS = {
    "D1.1", "D1.2", "D1.3", "D1.4",
    "D2.1", "D2.2", "D2.3",
    "D3.1", "D3.2", "D3.3", "D3.4",
    "D4.1", "D4.2", "D4.3", "D4.4",
    "D5.1",
}
R5_REQUIRED_ADR_FIELDS = (
    "Status", "Decision subject", "Relevant requirements", "Evidence and basis",
    "Dependencies on accepted R4 ADRs", "Viable alternatives and comparison",
    "Advantages and disadvantages", "Original-content fidelity implications",
    "Authored-content and total-conversion implications",
    "Security and determinism implications", "Verification strategy",
    "Outstanding assumptions", "Deferred implementation decisions",
    "Owner authorization status",
)


def check_r5_records(rep: Report) -> None:
    """Narrow internal-consistency checks for the R5 research/ADR/owner-review records.

    Skips cleanly when no R5 documents are present. Validates structure and internal
    consistency only, never the truth or quality of prose.
    """
    paths = {key: os.path.join(RESEARCH, fname) for key, fname in R5_DOCS.items()}
    missing = [fname for key, fname in R5_DOCS.items() if not os.path.isfile(paths[key])]
    if len(missing) == len(R5_DOCS):
        rep.skip("R5 research records", "no R5 research documents present in this research tree")
        return
    if not rep.check(not missing, "all R5 research documents exist", ", ".join(missing)):
        return
    texts = {key: read(path) for key, path in paths.items()}

    # --- 48 requirements: definitions, uniqueness, classes, reference resolution
    req_sec = _between(texts["research"], "## 3.", "## 4.")
    req_rows: list[tuple[str, str]] = []
    for cells in _table_rows(req_sec):
        if len(cells) >= 2 and re.fullmatch(r"REQ-R5-\d+", cells[0].strip("* ")):
            req_rows.append((cells[0].strip("* "), cells[1].strip("* ")))
    req_ids = [rid for rid, _ in req_rows]
    rep.check(len(req_rows) == 48, "research defines 48 R5 requirements", f"found {len(req_rows)}")
    dupes = sorted({rid for rid in req_ids if req_ids.count(rid) > 1})
    rep.check(not dupes, "R5 requirement IDs are unique in the research table", ", ".join(dupes))
    missing_ids = sorted(R5_REQ_IDS - set(req_ids))
    extra_ids = sorted(set(req_ids) - R5_REQ_IDS)
    rep.check(not missing_ids and not extra_ids, "research requirement IDs are REQ-R5-001…048",
              f"missing {missing_ids}, extra {extra_ids}")
    bad_classes = [f"{rid}:{cls}" for rid, cls in req_rows if cls not in {"ESS", "BND", "ADV"}]
    rep.check(not bad_classes, "every R5 requirement carries one of ESS/BND/ADV",
              ", ".join(bad_classes))

    definitions: dict[str, list[str]] = {}
    for fname in sorted(os.listdir(RESEARCH)):
        if not fname.endswith(".md"):
            continue
        txt = read(os.path.join(RESEARCH, fname))
        for pat in (r"(?m)^\|\s*\*{0,2}(REQ-R5-\d+)\*{0,2}\s*\|",
                    r"(?m)^#{2,4}\s+(REQ-R5-\d+)\b"):
            for m in re.finditer(pat, txt):
                definitions.setdefault(m.group(1), []).append(fname)
    duplicate_defs = sorted(rid for rid, files in definitions.items() if len(files) > 1)
    rep.check(not duplicate_defs, "R5 requirement definitions are unique across research documents",
              ", ".join(duplicate_defs))
    rep.check(set(definitions) == R5_REQ_IDS,
              "research documents define exactly the 48 R5 requirements",
              f"defined {len(definitions)}, missing {sorted(R5_REQ_IDS - set(definitions))}, "
              f"extra {sorted(set(definitions) - R5_REQ_IDS)}")
    bad_req_refs: set[str] = set()
    for key in R5_DOCS:
        for m in re.finditer(r"REQ-R5-\d+", texts[key]):
            if m.group(0) not in R5_REQ_IDS:
                bad_req_refs.add(m.group(0))
    rep.check(not bad_req_refs, "every REQ-R5 reference resolves to a defined requirement",
              ", ".join(sorted(bad_req_refs)))

    # --- 16 ADRs: identifiers, required fields, status, R5/R4 references
    adr_sec = _between(texts["adr"], "## 1.", "## 2.")
    parts = re.split(r"(?m)^### (ADR-R5-\d+)[^\n]*\n", adr_sec)
    adr_ids = parts[1::2]
    adr_pairs = [(parts[i], parts[i + 1]) for i in range(1, len(parts), 2)]
    rep.check(len(adr_ids) == 16, "ADR register defines 16 R5 ADRs", f"found {len(adr_ids)}")
    dupes = sorted({aid for aid in adr_ids if adr_ids.count(aid) > 1})
    rep.check(not dupes, "R5 ADR identifiers are unique", ", ".join(dupes))
    rep.check(set(adr_ids) == R5_ADR_IDS, "R5 ADR identifiers are ADR-R5-001…016",
              f"missing {sorted(R5_ADR_IDS - set(adr_ids))}, extra {sorted(set(adr_ids) - R5_ADR_IDS)}")
    heading_adrs: list[str] = []
    for key in R5_DOCS:
        heading_adrs += re.findall(r"(?m)^#{2,4}\s+(ADR-R5-\d+)\b", texts[key])
    rep.check(len(heading_adrs) == 16 and set(heading_adrs) == R5_ADR_IDS,
              "R5 ADR headings are unique across R5 documents",
              f"found {len(heading_adrs)} headings")
    adr_status_text: dict[str, str] = {}
    for aid, body in adr_pairs:
        labels = [m.group(1).strip()
                  for m in re.finditer(r"(?m)^-\s*\*\*([^*]+?):\*\*", body)]
        missing_fields = [f for f in R5_REQUIRED_ADR_FIELDS if f not in labels]
        rep.check(not missing_fields, f"{aid} has all required fields", ", ".join(missing_fields))
        rep.check(any(label.startswith("Recommendation") for label in labels),
                  f"{aid} has a recommendation field", "no Recommendation field")
        reqs = re.findall(r"REQ-R5-\d+", body)
        rep.check(any(rid in R5_REQ_IDS for rid in reqs),
                  f"{aid} references at least one R5 requirement", "no valid REQ-R5 reference")
        r4refs = re.findall(r"ADR-R4-\d+", body)
        rep.check(any(rid in R4_ADR_IDS for rid in r4refs),
                  f"{aid} references an accepted R4 ADR dependency", "no valid ADR-R4 reference")
        sm = re.search(r"(?m)^-\s*\*\*Status:\*\*\s*(.+)$", body)
        adr_status_text[aid] = sm.group(1).strip() if sm else ""

    bad_adr_refs: set[str] = set()
    bad_r4_refs: set[str] = set()
    for key in R5_DOCS:
        for m in re.finditer(r"ADR-R5-\d+", texts[key]):
            if m.group(0) not in R5_ADR_IDS:
                bad_adr_refs.add(m.group(0))
        for m in re.finditer(r"ADR-R4-\d+", texts[key]):
            if m.group(0) not in R4_ADR_IDS:
                bad_r4_refs.add(m.group(0))
    rep.check(not bad_adr_refs, "every ADR-R5 reference resolves to a defined ADR",
              ", ".join(sorted(bad_adr_refs)))
    rep.check(not bad_r4_refs, "every ADR-R4 reference resolves to an accepted R4 ADR",
              ", ".join(sorted(bad_r4_refs)))

    # --- decision-group membership and status consistency
    grp_sec = _between(texts["adr"], "## 2.", "## 3.")
    group_rows: list[tuple[str, list[str]]] = []
    for cells in _table_rows(grp_sec):
        if len(cells) >= 2:
            m = re.match(r"^\*{0,2}(D[1-5])\b", cells[0])
            if m:
                group_rows.append((m.group(1), re.findall(r"ADR-R5-\d{3}", cells[1])))
    flat = [aid for _, ids in group_rows for aid in ids]
    rep.check(len(group_rows) == 5 and {g for g, _ in group_rows} == set(R5_GROUPS),
              "R5 ADR register lists all five decision groups",
              f"found {sorted(g for g, _ in group_rows)}")
    rep.check(len(flat) == len(set(flat)), "each R5 ADR appears once in the decision-group table",
              ", ".join(sorted({aid for aid in flat if flat.count(aid) > 1})))
    rep.check(set(flat) == R5_ADR_IDS, "R5 decision-group table covers all 16 ADRs",
              f"missing {sorted(R5_ADR_IDS - set(flat))}, extra {sorted(set(flat) - R5_ADR_IDS)}")
    reg_groups = {g: set(ids) for g, ids in group_rows}
    for g, want in R5_GROUPS.items():
        rep.check(reg_groups.get(g) == want, f"register group {g} membership preserved",
                  f"found {sorted(reg_groups.get(g, set()))}")

    status_rows: list[tuple[str, str, str, str]] = []
    for cells in _table_rows(texts["owner"]):
        if len(cells) >= 4 and re.fullmatch(r"ADR-R5-\d{3}", cells[0].strip("* ")):
            status_rows.append((cells[0].strip("* "), cells[1].strip(),
                                cells[2].strip("* ").strip(), cells[3].strip()))
    s_ids = [r[0] for r in status_rows]
    rep.check(len(status_rows) == 16, "owner status register has 16 R5 rows", f"found {len(status_rows)}")
    rep.check(len(s_ids) == len(set(s_ids)), "owner status register R5 ADR IDs are unique",
              ", ".join(sorted({x for x in s_ids if s_ids.count(x) > 1})))
    rep.check(set(s_ids) == R5_ADR_IDS, "owner status register covers ADR-R5-001…016",
              f"missing {sorted(R5_ADR_IDS - set(s_ids))}, extra {sorted(set(s_ids) - R5_ADR_IDS)}")
    for aid, group, status, decision in status_rows:
        reg_grp = next((g for g, ids in reg_groups.items() if aid in ids), None)
        rep.check(group == reg_grp, f"{aid} group matches the R5 decision-group table",
                  f"status {group}, register {reg_grp}")
        low = status.lower()
        st = adr_status_text.get(aid, "")
        if low == "pending owner review":
            rep.check("Proposed — pending owner authorization" in st,
                      f"{aid} is marked proposed while pending", st[:100])
        elif low.startswith("accepted"):
            rep.check("Accepted — owner authorized" in st,
                      f"{aid} is marked accepted after owner decision", st[:100])
            rep.check(decision not in ("", "—", "-"),
                      f"{aid} accepted status records the owner decision", "empty decision")
        else:
            rep.check(False, f"{aid} has a recognized owner status", repr(status))
        gm = re.search(r"\(Group (D[1-5])\)", st)
        rep.check(bool(gm) and gm.group(1) == group,
                  f"{aid} ADR status names its R5 decision group", st[:100])

    group_heads = re.findall(r"(?m)^##\s+(D[1-5])\s+—", texts["owner"])
    rep.check(len(group_heads) == 5 and set(group_heads) == set(R5_GROUPS),
              "owner decision preparation has D1–D5 group headings", f"found {group_heads}")
    sub_heads = re.findall(r"(?m)^###\s+(D[1-5]\.\d+)\s+—", texts["owner"])
    rep.check(len(sub_heads) == len(set(sub_heads)),
              "owner R5 sub-decision headings are unique",
              ", ".join(sorted({x for x in sub_heads if sub_heads.count(x) > 1})))
    rep.check(set(sub_heads) == R5_SUBDECISIONS,
              "owner decision preparation has all expected R5 sub-decision headings",
              f"missing {sorted(R5_SUBDECISIONS - set(sub_heads))}, "
              f"extra {sorted(set(sub_heads) - R5_SUBDECISIONS)}")

    # --- research domain coverage table
    cov = _between(texts["research"], "## 20.")
    cov_rows: list[tuple[str, str]] = []
    for cells in _table_rows(cov):
        if len(cells) >= 3:
            m = re.match(r"^([A-L])\b", cells[0])
            if m:
                cov_rows.append((m.group(1), cells[2]))
    cov_doms = [d for d, _ in cov_rows]
    rep.check(set(cov_doms) == set("ABCDEFGHIJKL"), "R5 coverage table covers domains A–L",
              f"found {sorted(set(cov_doms))}")
    rep.check(len(cov_doms) == len(set(cov_doms)),
              "R5 coverage table has one row per domain",
              ", ".join(sorted({x for x in cov_doms if cov_doms.count(x) > 1})))
    covered_adrs: set[str] = set()
    bad_cov: set[str] = set()
    for _, cell in cov_rows:
        for m in re.finditer(r"ADR-R5-(\d{3})", cell):
            aid = f"ADR-R5-{m.group(1)}"
            (covered_adrs if aid in R5_ADR_IDS else bad_cov).add(aid)
    rep.check(not bad_cov, "R5 coverage table references only defined R5 ADRs",
              ", ".join(sorted(bad_cov)))
    missing_cov = sorted(R5_ADR_IDS - covered_adrs)
    rep.check(not missing_cov, "R5 coverage table includes every R5 ADR", ", ".join(missing_cov))

    # --- capability-scenario coverage (S1–S14)
    scn_sec = _between(texts["research"], "## 17.", "## 18.")
    scn_rows: list[list[str]] = []
    for cells in _table_rows(scn_sec):
        if len(cells) >= 10 and re.fullmatch(r"S\d+", cells[0].strip("* ")):
            scn_rows.append(cells)
    scn_ids = [c[0].strip("* ") for c in scn_rows]
    want_scn = {f"S{n}" for n in range(1, 15)}
    rep.check(len(scn_rows) == 14, "R5 scenario table has 14 scenarios", f"found {len(scn_rows)}")
    rep.check(len(scn_ids) == len(set(scn_ids)), "R5 scenario identifiers are unique",
              ", ".join(sorted({x for x in scn_ids if scn_ids.count(x) > 1})))
    rep.check(set(scn_ids) == want_scn, "R5 scenarios are S1–S14",
              f"missing {sorted(want_scn - set(scn_ids))}, extra {sorted(set(scn_ids) - want_scn)}")
    for cells in scn_rows:
        sid = cells[0].strip("* ")
        reqs = set(re.findall(r"REQ-R5-\d+", cells[2]))
        rep.check(bool(reqs) and reqs <= R5_REQ_IDS,
                  f"{sid} scenario references defined R5 requirements",
                  ", ".join(sorted(reqs - R5_REQ_IDS)) or "none")
        r4refs = set(re.findall(r"ADR-R4-\d+", cells[3]))
        rep.check(bool(r4refs) and r4refs <= R4_ADR_IDS,
                  f"{sid} scenario references accepted R4 ADRs",
                  ", ".join(sorted(r4refs - R4_ADR_IDS)) or "none")
        r5refs = set(re.findall(r"ADR-R5-\d+", cells[4]))
        rep.check(bool(r5refs) and r5refs <= R5_ADR_IDS,
                  f"{sid} scenario references defined R5 ADRs",
                  ", ".join(sorted(r5refs - R5_ADR_IDS)) or "none")
        rep.check(all(cells[i].strip() not in ("", "—", "-") for i in (5, 6, 7, 8, 9)),
                  f"{sid} scenario records mechanisms, boundaries, validation, compatibility/security and gaps/decisions",
                  "empty required evaluation cell")

    # --- closure audit: domain/scenario coverage, disposition, ADR references
    cl_sec = _between(texts["closure"], "## 2.", "## 3.")
    cl_doms: list[str] = []
    for cells in _table_rows(cl_sec):
        if cells:
            m = re.match(r"^([A-L])\b", cells[0])
            if m:
                cl_doms.append(m.group(1))
    rep.check(set(cl_doms) == set("ABCDEFGHIJKL"), "R5 closure audit domain table covers A–L",
              f"found {sorted(set(cl_doms))}")
    rep.check(len(cl_doms) == len(set(cl_doms)),
              "R5 closure audit domain table has one row per domain",
              ", ".join(sorted({x for x in cl_doms if cl_doms.count(x) > 1})))
    rep.check("CONDITIONAL PASS" in texts["closure"],
              "R5 closure audit states CONDITIONAL PASS", "disposition text absent")
    closure_r5 = set(re.findall(r"ADR-R5-\d{3}", texts["closure"]))
    missing_cl = sorted(R5_ADR_IDS - closure_r5)
    bad_cl = sorted(closure_r5 - R5_ADR_IDS)
    rep.check(not missing_cl, "R5 closure audit references all 16 R5 ADRs", ", ".join(missing_cl))
    rep.check(not bad_cl, "R5 closure audit references only defined R5 ADRs", ", ".join(bad_cl))
    cl_scn = _between(texts["closure"], "## 3.", "## 4.")
    cl_sids = {m.group(1) for m in re.finditer(r"(?m)^\|\s*(S\d+)\b", cl_scn)}
    rep.check(cl_sids == {f"S{n}" for n in range(1, 15)},
              "R5 closure audit scenario table covers S1–S14",
              f"missing {sorted({f'S{n}' for n in range(1, 15)} - cl_sids)}")
    low_cl = texts["closure"].lower()
    rep.check("no r5 adr is accepted" in low_cl or "remain proposed" in low_cl,
              "R5 closure audit records R5 ADRs as proposed only", "no proposed-only statement")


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
    check_r4_records(rep)
    check_r5_records(rep)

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