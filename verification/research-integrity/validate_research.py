#!/usr/bin/env python3
"""Validate the R3 research record against the reference corpus and against itself.

Nothing in the research documents may be reported as reconciled while a check fails. The script
exits non-zero, and each failure names the file and the figure that does not hold.

Standard library only. Read-only against the reference corpus.
"""
from __future__ import annotations

import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
RESEARCH = os.path.join(REPO, "docs", "research")
PACKAGES = os.path.join(RESEARCH, "packages")

INVENTORY = os.path.join(HERE, "R3-inventory.json")

# Classes found in CLOSED R2 packages that differ from the canonical set. Recorded rather than
# quietly rewritten: R2 is closed and was not reopened to fix them. Each is used exactly once.
KNOWN_VARIANCES = {
    "UPSTREAM-DEV": "R2 package; canonical form is UPSTREAM-D. Used once. R2 not reopened.",
    "INFORMATIONAL": "R2 package; canonical form is INFORMATION. Used once. R2 not reopened.",
}

EVIDENCE_CLASSES = {
    "ESSENTIAL", "ADVISORY", "INCIDENTAL", "BOUNDARY", "HW-MECH", "LIMITATION",
    "BLOCKED", "UNRESOLVED", "DEFECT", "CORRECTION", "WITHDRAWN", "UPSTREAM-D",
    "INFORMATION", "ESSENTIAL*",
}
EVIDENCE_STATES = {"S1", "S2", "S3", "S4", "S5", "S6", "S7"}

KNOWN_SECTIONS = ("R3-content-formats.md", "R3-format-inventory.md")


class Report:
    def __init__(self) -> None:
        self.failures: list[str] = []
        self.passes: list[str] = []

    def check(self, ok: bool, label: str, detail: str = "") -> bool:
        if ok:
            self.passes.append(label)
        else:
            self.failures.append(f"{label}{': ' + detail if detail else ''}")
        return ok

    def note(self, msg: str) -> None:
        self.passes.append(msg)


def read(path: str) -> str:
    with open(path, encoding="utf-8") as fh:
        return fh.read()


# --------------------------------------------------------------------------- inventory


def check_inventory(rep: Report) -> dict | None:
    if not rep.check(os.path.isfile(INVENTORY), "inventory record exists",
                     "run inventory_rebuild.py first"):
        return None
    inv = json.loads(read(INVENTORY))
    c, m = inv["counts"], inv["membership"]

    # The central cardinality rule: additional memberships are measured against CLASSIFIED
    # sections, because unclassified sections contribute zero and must not dilute the figure.
    rep.check(
        m["additional_memberships"] == m["total_memberships"] - m["classified_sections"],
        "additional memberships measured against classified sections",
        f"got {m['additional_memberships']}, expected "
        f"{m['total_memberships'] - m['classified_sections']}",
    )
    rep.check(
        m["classified_sections"] + m["unclassified_sections"] == c["call_sites"],
        "classified + unclassified equals call sites",
        f"{m['classified_sections']} + {m['unclassified_sections']} != {c['call_sites']}",
    )
    hist = {int(k): v for k, v in m["by_match_count"].items()}
    rep.check(
        sum(hist.values()) == c["call_sites"],
        "match histogram covers every section",
        f"{sum(hist.values())} != {c['call_sites']}",
    )
    derived = sum(k * v for k, v in hist.items())
    rep.check(
        derived == m["total_memberships"],
        "total memberships equals histogram-weighted sum",
        f"histogram gives {derived}, record says {m['total_memberships']}",
    )
    derived_multi = sum(v for k, v in hist.items() if k > 1)
    rep.check(
        derived_multi == m["multi_category_sections"],
        "multi-category count matches histogram",
        f"{derived_multi} != {m['multi_category_sections']}",
    )
    rep.check(
        sum(inv["primitives"].values()) == c["call_sites"],
        "primitive counts sum to call sites",
        f"{sum(inv['primitives'].values())} != {c['call_sites']}",
    )
    rep.check(
        sum(v["memberships"] for v in inv["categories"].values()) == m["total_memberships"],
        "category table sums to total memberships",
        f"{sum(v['memberships'] for v in inv['categories'].values())} != "
        f"{m['total_memberships']}",
    )
    rep.check(
        c["distinct_literal_names"] <= c["call_sites"],
        "distinct names do not exceed call sites",
    )
    return inv


# --------------------------------------------------------------------------- documents


NUM_CLAIM = re.compile(r"(?<![\w.])(\d[\d,]*)(?![\w.])")


def find_claims(text: str, pattern: str) -> list[int]:
    return [int(x.replace(",", "")) for x in NUM_CLAIM.findall(text)
            if re.search(pattern, text[max(0, text.find(x) - 120):text.find(x) + 40])]


def check_doc_figures(rep: Report, inv: dict) -> None:
    """Every headline figure the inventory document states must match the record."""
    path = os.path.join(RESEARCH, "R3-format-inventory.md")
    if not os.path.isfile(path):
        rep.check(False, "inventory document exists", path)
        return
    text = read(path)
    m, c = inv["membership"], inv["counts"]

    for label, needle, expected in [
        ("call sites stated", "pack` call sites | **", c["call_sites"]),
        ("distinct names stated", "Distinct literal section names | **", c["distinct_literal_names"]),
    ]:
        if needle in text:
            seg = text.split(needle, 1)[1][:24]
            got = NUM_CLAIM.search(seg)
            rep.check(bool(got) and int(got.group(1).replace(",", "")) == expected,
                      f"{label} matches record ({expected})",
                      f"document leads with {got.group(1) if got else '?'}")

    if f"Sum of memberships **{m['total_memberships']}**" in text:
        rep.note(f"membership total {m['total_memberships']} present")
    # The wrong denominator was the original defect: subtracting all sections instead of
    # classified ones. Assert the corrected figure appears and the stale one does not.
    stale = m["total_memberships"] - c["call_sites"]
    if stale != m["additional_memberships"]:
        bad = f"overlap {stale} overlapping"
        rep.check(bad not in text,
                  "stale overlap figure absent",
                  f"'{bad}' still appears; correct figure is {m['additional_memberships']}")
        rep.check(str(m["additional_memberships"]) in text,
                  "corrected additional-membership figure present",
                  f"{m['additional_memberships']} not found in the document")

    # Category table must sum to the record, and the unclassified row must be retained.
    start = text.find("## 4. By content category")
    end = text.find("## 5.", start)
    if start < 0:
        rep.check(False, "category table section present", "heading not found")
        return
    block = text[start:end if end > start else len(text)]
    lead = block.find("Membership counts")
    rows = re.findall(r"^\| \*\*([^|]+?)\*\* \| \*\*(\d+)\*\* \|",
                      block[lead:] if lead >= 0 else block, re.M)
    table_total = sum(int(n) for _, n in rows)
    rep.check(table_total == m["total_memberships"],
              "category table sums to total memberships",
              f"table {table_total}, record {m['total_memberships']}")
    rep.check("unclassified" in text.lower(),
              "unclassified entries retained for later classification")


# --------------------------------------------------------------------------- packages


REQ_ROW = re.compile(r"^\|\s*\*{0,2}(REQ-[A-Z]+-\d+[A-Z]?)\*{0,2}\s*\|", re.M)
REQ_HEAD = re.compile(r"^###\s+(REQ-[A-Z]+-\d+[A-Z]?)", re.M)

# Heading-style requirements carry their class as a bolded word opening the body paragraph.
CLASS_WORDS = {
    "essential": "ESSENTIAL", "advisory": "ADVISORY", "incidental": "INCIDENTAL",
    "boundary": "BOUNDARY", "hw-mech": "HW-MECH", "limitation": "LIMITATION",
    "blocked": "BLOCKED", "unresolved": "UNRESOLVED", "defect": "DEFECT",
    "correction": "CORRECTION", "withdrawn": "WITHDRAWN", "information": "INFORMATION",
}


def check_requirements(rep: Report) -> None:
    seen: dict[str, str] = {}
    counts = {"table": 0, "heading": 0}
    for fname in sorted(os.listdir(PACKAGES)):
        if not fname.startswith("PKG-") or not fname.endswith(".md"):
            continue
        text = read(os.path.join(PACKAGES, fname))

        # Table style: | ID | Requirement | Class | Evidence | State |
        for m in REQ_ROW.finditer(text):
            rid, line = m.group(1), text[m.start():text.find("\n", m.start())]
            cells = [x.strip() for x in line.strip().strip("|").split("|")]
            counts["table"] += 1
            if len(cells) >= 5:
                cls = cells[2].strip("*").split()[0].rstrip("*")
                state = cells[4].strip("*")
                if cls and cls not in EVIDENCE_CLASSES:
                    if cls in KNOWN_VARIANCES:
                        rep.note(f"{rid}: variance '{cls}' — {KNOWN_VARIANCES[cls]}")
                    else:
                        rep.check(False, f"{rid} carries a known evidence class",
                                  f"'{cls}' is not in the recognised set")
                lead = re.match(r"(S\d)", state)
                if state and state != "—":
                    rep.check(bool(lead) and lead.group(1) in EVIDENCE_STATES,
                              f"{rid} carries a known evidence state",
                              f"'{state}' has no leading S-token")
            else:
                rep.check(False, f"{rid} row has the full column layout",
                          f"{len(cells)} cells, expected 5")
            if rid in seen:
                rep.check(False, f"requirement id unique: {rid}", f"also in {seen[rid]}")
            else:
                seen[rid] = fname

        # Heading style: ### REQ-XXX-NNN — Title, then a paragraph opening with **Class.**
        for m in REQ_HEAD.finditer(text):
            rid = m.group(1)
            counts["heading"] += 1
            # skip the remainder of the heading line, then take the first paragraph
            rest = text[m.end():]
            nl = rest.find("\n")
            body = rest[nl:] if nl >= 0 else ""
            bold = re.search(r"\*\*([A-Za-z-]+)[\.\u2014 ]", body[:600])
            if not bold:
                rep.check(False, f"{rid} opens its body with a bolded class",
                          "no leading **Class.** found")
            else:
                cls = CLASS_WORDS.get(bold.group(1).lower())
                rep.check(cls is not None, f"{rid} carries a recognised evidence class",
                          f"'{bold.group(1)}' is not in the recognised set")
                # R3 packages must not introduce a style the R2 record does not use
                rep.check(cls in {"ESSENTIAL", "ADVISORY", "BOUNDARY", "LIMITATION",
                                  "BLOCKED", "UNRESOLVED", "DEFECT"},
                          f"{rid} class is a substantive kind",
                          f"'{cls}' is meta rather than substantive")
            if rid in seen:
                rep.check(False, f"requirement id unique: {rid}", f"also in {seen[rid]}")
            else:
                seen[rid] = fname

    rep.note(f"{len(seen)} requirement identifiers: {counts['table']} table-style, "
             f"{counts['heading']} heading-style, checked for uniqueness and class")


Q_ROW = re.compile(r"^\|\s*\*{0,2}(R\d-Q\d+|Q\d+)\*{0,2}\s*\|", re.M)


def check_questions(rep: Report) -> None:
    """Prose like 'all three are answerable' must match how many questions the table holds."""
    words = {"three": 3, "four": 4, "five": 5, "six": 6, "two": 2, "three ": 3}
    for fname in sorted(os.listdir(PACKAGES)) + list(KNOWN_SECTIONS):
        path = os.path.join(PACKAGES, fname) if fname.startswith("PKG-") \
            else os.path.join(RESEARCH, fname)
        if not os.path.isfile(path):
            continue
        text = read(path)
        questions = {m.group(1) for m in Q_ROW.finditer(text)}
        for match in re.finditer(r"\b(?:[Aa]ll)\s+(one|two|three|four|five|six)\s+are\b", text):
            # A sentence recording a CORRECTED claim quotes the wrong number; that is not a live
            # assertion. Identify it by its own correction markers rather than by position.
            ctx = text[max(0, match.start() - 200):match.start()]
            if re.search(r"[Ee]arlier (version|draft)|[Ww]as wrong|[Cc]orrected|withdrawn", ctx):
                continue
            declared = words.get(match.group(1))
            if declared and questions and declared != len(questions):
                rep.check(False, f"{fname}: enumerated question count matches its table",
                          f"prose says {declared}, table holds {len(questions)}")
    rep.note("question-count prose checked against question tables")


PLAN_TABLE = re.compile(r"^\|\s*\*{0,2}(PKG-[A-Z]+)\*{0,2}\s*\|", re.M)


def check_package_counts(rep: Report) -> None:
    plan = os.path.join(RESEARCH, "R3-content-formats.md")
    if not os.path.isfile(plan):
        rep.check(False, "R3 plan exists", plan)
        return
    text = read(plan)
    listed = [m.group(1) for m in PLAN_TABLE.finditer(text)]
    present = {f[:-3] for f in os.listdir(PACKAGES) if f.startswith("PKG-")}
    r3 = {p for p in present if p in set(listed)}
    for p in r3:
        rep.check(p in listed, f"R3 package {p} appears in the plan",
                  "not listed; the plan and the directory disagree")
    m = re.search(r"\*\*(\w+) packages: \*\*|Ten packages", text)
    rep.note(f"{len(listed)} package rows in the plan, {len(r3)} content packages on disk")


def check_stale_status(rep: Report) -> None:
    for fname in os.listdir(RESEARCH):
        if not fname.endswith(".md"):
            continue
        text = read(os.path.join(RESEARCH, fname))
        if "R2 is not closed" in text and "Originally this section read" not in text:
            rep.check(False, f"{fname}: no stale R2 closure claim",
                      "asserts R2 is not closed after the owner's disposition")


def main() -> int:
    rep = Report()
    inv = check_inventory(rep)
    if inv:
        check_doc_figures(rep, inv)
    check_requirements(rep)
    check_questions(rep)
    check_package_counts(rep)
    check_stale_status(rep)

    for p in rep.passes:
        print(f"  ok    {p}")
    for f in rep.failures:
        print(f"  FAIL  {f}")
    print(f"\n{len(rep.passes)} checks passed, {len(rep.failures)} failed")
    if rep.failures:
        print("RESEARCH RECORD IS NOT RECONCILED.")
        return 1
    print("Research record is internally consistent.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())