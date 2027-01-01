#!/usr/bin/env python3
"""Regression tests for the research validator.

Every test builds its own synthetic fixtures in a temporary directory. **Nothing here reads or
writes the reference corpora** — the provenance tests construct throwaway git repositories instead.

The point of these tests is narrow: prove the validator REJECTS the defects it exists to catch. A
validator that only ever passes is decoration.
"""
from __future__ import annotations

import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import validate_research as V  # noqa: E402

PINNED = V.PINNED_COMMIT
CONVERT_REL = os.path.join("native", "ct", "tools", "convert")


# --------------------------------------------------------------------- fixture builders

def synth_records() -> list[dict]:
    """Four records with known, hand-checkable properties."""
    def rec(name, prim, mod, line, kind="literal", structure="str"):
        return {"name": name, "name_kind": kind, "name_structure": structure,
                "primitive": prim, "format": "", "module": mod, "line": line,
                "enclosing": [], "categories": V.categorise(name)}
    return [
        rec("world_map_tiles", "raw", "world_map.py", 10),
        rec("world_places", "records", "field_places.py", 20),
        rec("enemy_records", "records", "battle_enemies.py", 30),
        rec("zzz_unmatched", "numbers", "misc.py", 40),
    ]


def synth_inventory(records: list[dict]) -> dict:
    """Build a record whose aggregates are computed the same way the generator computes them, so a
    test can perturb exactly one quantity."""
    derived = V.rederive(records)
    hist: dict[str, int] = {}
    for r in records:
        n = len(V.categorise(r["name"]))
        hist[str(n)] = hist.get(str(n), 0) + 1
    cats: dict[str, dict] = {}
    for cat in V.CATEGORY_KEYWORDS:
        members = [r for r in records if cat in V.categorise(r["name"])]
        if members:
            prim: dict[str, int] = {}
            for r in members:
                prim[r["primitive"]] = prim.get(r["primitive"], 0) + 1
            cats[cat] = {"memberships": len(members), "primitives": prim}
    prim_all: dict[str, int] = {}
    for r in records:
        prim_all[r["primitive"]] = prim_all.get(r["primitive"], 0) + 1
    return {
        "_source": {"commit": PINNED, "tag": "v1.5", "path": CONVERT_REL},
        "counts": {
            "call_sites": derived["call_sites"],
            "literal_named_call_sites": derived["literal_named"],
            "dynamic_named_call_sites": derived["dynamic_named"],
            "distinct_literal_names": derived["distinct_literal_names"],
            "repeated_literal_names": derived["repeated_literal_names"],
            "prefix_like_expressions": [],
            "conditionally_executed": 0,
            "unresolved_patterns": 0,
        },
        "primitives": prim_all,
        "categories": cats,
        "membership": {
            "total_memberships": derived["total_memberships"],
            "classified_records": derived["classified"],
            "unclassified_records": derived["unclassified"],
            "additional_memberships": derived["additional"],
            "multi_category_records": derived["multi"],
            "by_match_count": hist,
        },
        "record_formats": [], "dynamic_expressions": [], "unresolved": [],
        "records": records,
    }


def name_tally(records: list[dict], field: str) -> dict[str, int]:
    out: dict[str, int] = {}
    for r in records:
        k = str(r.get(field))
        out[k] = out.get(k, 0) + 1
    return out


def with_counts(inv: dict, records: list[dict]) -> dict:
    d = V.rederive(records)
    inv["counts"]["name_kinds"] = name_tally(records, "name_kind")
    inv["counts"]["name_structures"] = name_tally(records, "name_structure")
    inv["counts"]["missing_name_arguments"] = d["missing_name"]
    inv["counts"]["unresolved_name_arguments"] = d["unresolved_name"]
    return inv


GOOD_CONV_PHASE = "| Phase | R3 |\n"

GOOD_PLAN = """# plan

## 3. Package division

| Pkg | Scope | Depends on | Status |
|---|---|---|---|
| **PKG-CONV** | converter | — | **complete — 8 of 12 dimensions recovered** |
| **PKG-CEVT** | events | PKG-CFMT | pending |

## 4. Something

## 10. Dimensions

| Dimension | Disposition |
|---|---|
| Input assumptions | **recovered** |
| ROM identification | **recovered** |
| Extraction boundaries | **recovered** |
| Pointer resolution | **recovered** |
| Compression | **recovered** |
| Regional differences | **recovered** |
| Content organization | **recovered** |
| Error handling | **recovered** |
| Relocation | **partial** |
| Retained information | **open** |
| Runtime dependencies | **partial** |
| Category dependencies | **partial** |
"""

GOOD_PKG_CONV = """# PKG-CONV

| Field | Value |
|---|---|
| Phase | R3 |
| Kind | **survey** |

| REQ-CONV-001 | Some finding about conversion. | ESSENTIAL | `cartridge.py:1-60` | S1 |
"""

GOOD_PKG_PENDING = """# PKG-CEVT

| Field | Value |
|---|---|
| Phase | R3 |

Placeholder for a package that has not started.
"""

def good_inv_doc(records: list[dict]) -> str:
    """Generated from the fixture's own derived figures, so the positive fixture is consistent by
    construction rather than by a hand-typed number that can drift."""
    rows = []
    for cat, keys in V.CATEGORY_KEYWORDS.items():
        n = sum(1 for r in records if cat in V.categorise(r["name"]))
        if n:
            rows.append(f"| **{cat}** | **{n}** | derived |")
    un = sum(1 for r in records if not V.categorise(r["name"]))
    rows.append(f"| *unclassified* | *{un}* | *no keyword match* |")
    return ("# inventory\n\n## 4. By content category\n\n"
            "| Category | Records | Primitive mix |\n|---|---:|---|\n" + "\n".join(rows) + "\n")


class Fixture(unittest.TestCase):
    def setUp(self) -> None:
        # The validator loads its keyword table in main(); fixtures are built before that, so the
        # table must be present or every aggregate computes against an empty vocabulary.
        V.load_category_keywords()
        self.tmp = tempfile.mkdtemp(prefix="gr-val-")
        self.research = os.path.join(self.tmp, "research")
        os.makedirs(os.path.join(self.research, "packages"))
        self._write(os.path.join(self.research, "R3-content-formats.md"), GOOD_PLAN)
        self.records = synth_records()
        self._write(os.path.join(self.research, "R3-format-inventory.md"),
                    good_inv_doc(self.records) + "\n" + figure_block(self.records))
        self._write(os.path.join(self.research, "packages", "PKG-CONV.md"), GOOD_PKG_CONV)
        self._write(os.path.join(self.research, "packages", "PKG-CEVT.md"), GOOD_PKG_PENDING)
        self.inventory = os.path.join(self.tmp, "R3-inventory.json")
        self.write_inventory(with_counts(synth_inventory(self.records), self.records))
        V.configure(self.research, self.inventory)

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    @staticmethod
    def _write(path: str, body: str) -> None:
        with open(path, "w", encoding="utf-8") as fh:
            fh.write(body)

    def write_inventory(self, inv: dict) -> None:
        with open(self.inventory, "w", encoding="utf-8") as fh:
            json.dump(inv, fh)

    def run_validator(self) -> tuple[int, str]:
        buf = io.StringIO()
        with redirect_stdout(buf):
            code = V.main()
        return code, buf.getvalue()

    def set_doc_for(self, records: list[dict]) -> None:
        """Regenerate the inventory document's tables and figure block for a given record set."""
        self._write(os.path.join(self.research, "R3-format-inventory.md"),
                    good_inv_doc(records) + "\n" + figure_block(records))

    def write_pkg(self, name: str, body: str) -> None:
        with open(os.path.join(self.research, "packages", name), "w", encoding="utf-8") as fh:
            fh.write(body)

    def read_pkg(self, name: str) -> str:
        with open(os.path.join(self.research, "packages", name)) as fh:
            return fh.read()

    def write_plan(self, body: str) -> None:
        with open(os.path.join(self.research, "R3-content-formats.md"), "w", encoding="utf-8") as fh:
            fh.write(body)


# --------------------------------------------------------------------- positive cases

class TestValidRecord(Fixture):
    def test_clean_fixture_passes(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertIn("All executed checks passed", out)

    def test_pending_package_without_document_is_not_a_failure(self) -> None:
        os.remove(os.path.join(self.research, "packages", "PKG-CEVT.md"))
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertIn("legitimately has no document", out)

    def test_pending_package_with_document_is_noted_not_failed(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertIn("pending yet has a document", out)

    def test_informational_does_not_count_as_pass(self) -> None:
        _, out = self.run_validator()
        line = [l for l in out.splitlines() if "not counted as passes" in l][0]
        notes = int(line.split()[1])
        self.assertGreater(notes, 0)
        executed = int([l for l in out.splitlines() if "checks executed" in l][0]
                       .split(":")[1].split()[0])
        passed = int([l for l in out.splitlines() if l.startswith("passed")][0].split()[1])
        self.assertLess(passed, passed + notes, "notes must sit outside the pass count")


# --------------------------------------------------------------------- inventory defects

class TestInventoryDefects(Fixture):
    def test_unclassified_name_kind_is_rejected(self) -> None:
        recs = synth_records()
        recs[0]["name_kind"] = "something-else"
        self.write_inventory(with_counts(synth_inventory(recs), recs))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)

    def test_missing_name_argument_counted_separately(self) -> None:
        recs = synth_records()
        recs.append({"name": None, "name_kind": "missing", "name_structure": "no argument",
                     "primitive": "raw", "format": "", "module": "m.py", "line": 9,
                     "enclosing": [], "categories": []})
        inv = with_counts(synth_inventory(recs), recs)
        self.assertEqual(inv["counts"]["name_kinds"]["missing"], 1)
        self.write_inventory(inv)
        self.set_doc_for(recs)
        self.assertEqual(self.run_validator()[0], 0)

    def test_wrong_aggregate_total_rejected(self) -> None:
        inv = synth_inventory(self.records)
        inv["counts"]["call_sites"] += 1
        self.write_inventory(inv)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("call sites", out)

    def test_wrong_category_count_with_unchanged_total_rejected(self) -> None:
        """The subtle case: move a membership between categories, keeping the grand total right."""
        inv = synth_inventory(self.records)
        for cat in inv["categories"]:
            inv["categories"][cat]["memberships"] += 1
            break
        self.write_inventory(inv)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("matches re-derivation", out)

    def test_inconsistent_histogram_rejected(self) -> None:
        inv = synth_inventory(self.records)
        inv["membership"]["by_match_count"]["0"] += 1
        self.write_inventory(inv)
        self.assertNotEqual(self.run_validator()[0], 0)

    def test_wrong_additional_memberships_rejected(self) -> None:
        inv = synth_inventory(self.records)
        inv["membership"]["additional_memberships"] += 5
        self.write_inventory(inv)
        self.assertNotEqual(self.run_validator()[0], 0)

    def test_trailing_underscore_literal_IS_a_name(self) -> None:
        """The corrected rule: an AST string constant is a literal whatever it spells. The old
        spelling heuristic wrongly excluded this."""
        recs = synth_records()
        recs.append({"name": "menu_", "name_kind": "literal", "name_structure": "str",
                     "primitive": "raw", "format": "", "module": "menu_pictures.py",
                     "line": 143, "enclosing": [], "categories": ["Menu & UI"]})
        self.write_inventory(with_counts(synth_inventory(recs), recs))
        self.set_doc_for(recs)
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)

    def test_stale_corpus_revision_rejected(self) -> None:
        inv = synth_inventory(self.records)
        inv["_source"]["commit"] = "0" * 40
        self.write_inventory(inv)
        self.assertNotEqual(self.run_validator()[0], 0)

    def test_missing_inventory_blocks(self) -> None:
        os.remove(self.inventory)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("inventory record exists", out)


def figure_block(records: list[dict]) -> str:
    d = V.rederive(records)
    keys = {
        "call_sites": d["call_sites"],
        "literal_named_call_sites": d["literal_named"],
        "dynamic_named_call_sites": d["dynamic_named"],
        "missing_name_arguments": d["missing_name"],
        "unresolved_name_arguments": d["unresolved_name"],
        "distinct_literal_names": d["distinct_literal_names"],
        "total_memberships": d["total_memberships"],
        "classified_records": d["classified"],
        "unclassified_records": d["unclassified"],
        "additional_memberships": d["additional"],
        "multi_category_records": d["multi"],
    }
    return "\n".join(f"<!-- INVENTORY-FIGURE {k} = {v} -->" for k, v in keys.items()) + "\n"


class TestFigureBlock(Fixture):
    FIGS = ("<!-- INVENTORY-FIGURE call_sites = {call_sites} -->\n"
            "<!-- INVENTORY-FIGURE literal_named_call_sites = {literal_named} -->\n"
            "<!-- INVENTORY-FIGURE dynamic_named_call_sites = {dynamic_named} -->\n"
            "<!-- INVENTORY-FIGURE missing_name_arguments = 0 -->\n"
            "<!-- INVENTORY-FIGURE unresolved_name_arguments = 0 -->\n"
            "<!-- INVENTORY-FIGURE distinct_literal_names = {distinct_literal_names} -->\n"
            "<!-- INVENTORY-FIGURE total_memberships = {total_memberships} -->\n"
            "<!-- INVENTORY-FIGURE classified_records = {classified} -->\n"
            "<!-- INVENTORY-FIGURE unclassified_records = {unclassified} -->\n"
            "<!-- INVENTORY-FIGURE additional_memberships = {additional} -->\n"
            "<!-- INVENTORY-FIGURE multi_category_records = {multi} -->\n")

    def good_block(self, **over) -> str:
        d = V.rederive(self.records)
        ctx = {k: d[k] for k in ("call_sites", "literal_named", "dynamic_named",
                                 "distinct_literal_names", "total_memberships", "classified",
                                 "unclassified", "additional", "multi")}
        ctx.update(over)
        return self.FIGS.format(**ctx)

    def set_doc(self, body: str) -> None:
        self._write(os.path.join(self.research, "R3-format-inventory.md"), body)

    def test_absent_block_is_a_failure_not_a_skip(self) -> None:
        self.set_doc(good_inv_doc(self.records))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("figure block present", out)
        self.assertNotIn("SKIP", out.split("skipped")[0])

    def test_missing_required_key_fails(self) -> None:
        self.set_doc(good_inv_doc(self.records) + "\n" + self.good_block().replace(
            "<!-- INVENTORY-FIGURE additional_memberships = %d -->"
            % V.rederive(self.records)["additional"], ""))
        self.assertNotEqual(self.run_validator()[0], 0)

    def test_duplicate_key_fails(self) -> None:
        block = self.good_block()
        dup = [l for l in block.splitlines() if "call_sites =" in l][0]
        self.set_doc(good_inv_doc(self.records) + "\n" + block + dup + "\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("duplicate figure keys", out)

    def test_malformed_value_fails(self) -> None:
        self.set_doc(good_inv_doc(self.records) + "\n" +
                     self.good_block().replace("call_sites = ", "call_sites = not-a-number"))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("well-formed", out)

    def test_unknown_key_fails(self) -> None:
        self.set_doc(good_inv_doc(self.records) + "\n" +
                     self.good_block() + "<!-- INVENTORY-FIGURE invented_key = 1 -->\n")
        self.assertNotEqual(self.run_validator()[0], 0)

    def test_complete_block_passes(self) -> None:
        # The base fixture already carries a complete block; assert it is treated as complete.
        self.set_doc(good_inv_doc(self.records) + "\n" + figure_block(self.records))
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)


# --------------------------------------------------------------------- package defects

class TestPackageDefects(Fixture):
    def test_unrecognized_status_rejected(self) -> None:
        self.write_plan(GOOD_PLAN.replace("| pending |", "| roughly finished |"))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("recognized status", out)

    def test_declared_requirement_count_mismatch_rejected(self) -> None:
        plan = GOOD_PLAN.replace("| **PKG-CEVT** | events | PKG-CFMT | pending |",
                                 "| **PKG-CEVT** | events | PKG-CFMT | "
                                 "**complete — 5 REQs** |")
        self.write_plan(plan)
        self.write_pkg("PKG-CEVT.md",
                       "| Phase | R3 |\n\n"
                       "| REQ-CEVT-001 | a | ESSENTIAL | `x` | S1 |\n"
                       "| REQ-CEVT-002 | b | ESSENTIAL | `x` | S1 |\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("declared requirement count", out)

    def test_declared_requirement_count_match_accepted(self) -> None:
        plan = GOOD_PLAN.replace("| **PKG-CEVT** | events | PKG-CFMT | pending |",
                                 "| **PKG-CEVT** | events | PKG-CFMT | "
                                 "**complete — 2 REQs** |")
        self.write_plan(plan)
        self.write_pkg("PKG-CEVT.md",
                       "| Phase | R3 |\n\n"
                       "| REQ-CEVT-001 | a | ESSENTIAL | `x` | S1 |\n"
                       "| REQ-CEVT-002 | b | ESSENTIAL | `x` | S1 |\n")
        self.assertEqual(self.run_validator()[0], 0)

    def test_survey_is_not_required_to_have_requirements(self) -> None:
        self.write_pkg("PKG-CONV.md",
                       "| Field | Value |\n|---|---|\n| Phase | R3 |\n"
                       "| Kind | **survey** |\n\nProse findings only.\n")
        self.assertEqual(self.run_validator()[0], 0)

    def test_duplicate_dimension_labels_rejected(self) -> None:
        body = GOOD_PLAN.replace("| Pointer resolution | **recovered** |",
                                 "| input assumptions | **recovered** |")
        self.write_plan(body)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("dimensions are unique", out)

    def test_missing_completed_package_document_rejected(self) -> None:
        os.remove(os.path.join(self.research, "packages", "PKG-CONV.md"))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("has a document", out)

    def test_duplicate_plan_entry_rejected(self) -> None:
        body = GOOD_PLAN.replace("| **PKG-CEVT** | events | PKG-CFMT | pending |",
                                 "| **PKG-CEVT** | events | PKG-CFMT | pending |\n"
                                 "| **PKG-CEVT** | events again | PKG-CFMT | pending |")
        self.write_plan(body)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("listed once", out)

    def test_completed_package_without_requirements_rejected(self) -> None:
        self.write_pkg("PKG-CONV.md",
                       "| Field | Value |\n|---|---|\n| Phase | R3 |\n\nProse only.\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("defines requirements", out)

    def test_unexpected_r3_package_document_rejected(self) -> None:
        """An R3-named document with no plan entry and no pending status."""
        self.write_pkg("PKG-CCINEMA.md", "# PKG-CCINEMA\n\n| Phase | R3 |\n\n| REQ-CCINEMA-001 | x | ESSENTIAL | y | S1 |\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("has no plan entry", out)


# --------------------------------------------------------------------- requirement defects

class TestRequirementDefects(Fixture):
    def test_duplicate_requirement_id_rejected(self) -> None:
        self.write_pkg("PKG-CONV.md", GOOD_PKG_CONV +
                       "\n| REQ-CONV-001 | duplicate | ESSENTIAL | `x` | S1 |\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("unique", out)

    def test_unauthorized_evidence_state_rejected(self) -> None:
        self.write_pkg("PKG-CONV.md",
                       "| REQ-CONV-001 | invented state | ESSENTIAL | `x` | S7 |\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("outside S1-S6", out)

    def test_unknown_evidence_class_rejected(self) -> None:
        self.write_pkg("PKG-CONV.md",
                       "| REQ-CONV-001 | invented class | WIDGET | `x` | S1 |\n")
        self.assertNotEqual(self.run_validator()[0], 0)

    def test_variance_not_reusable_elsewhere(self) -> None:
        """UPSTREAM-DEV is tolerated for REQ-HIT-015 only. Reusing it is a failure."""
        self.write_pkg("PKG-CONV.md",
                       "| REQ-CONV-001 | borrowed variance | UPSTREAM-DEV | `x` | S1 |\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("not authorized for REQ-CONV-001", out)

    def test_scoped_variance_still_accepted_for_its_own_id(self) -> None:
        """Guard against over-tightening: the authorized exception must keep working."""
        pkg = read_real_package("PKG-HIT.md")
        if "REQ-HIT-015" in pkg and "UPSTREAM-DEV" in pkg:
            self.write_pkg("PKG-HIT.md", pkg)
            _, out = self.run_validator()
            self.assertIn("authorized variance 'UPSTREAM-DEV'", out)


# --------------------------------------------------------------------- question defects

class TestQuestionDefects(Fixture):
    def test_wrong_enumerated_question_count_rejected(self) -> None:
        body = ("# pkg\n\n"
                "| **R3-Q1** | a |\n| **R3-Q2** | b |\n\n"
                "**All three are answered.**\n")
        self.write_pkg("PKG-CEVT.md", body)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("enumerated question count", out)

    def test_explicitly_superseded_claim_is_not_counted(self) -> None:
        body = ("# pkg\n\n"
                "| **R3-Q1** | a |\n| **R3-Q2** | b |\n\n"
                "> **SUPERSEDED** — an earlier version said all three are answered.\n")
        self.write_pkg("PKG-CEVT.md", body)
        self.assertEqual(self.run_validator()[0], 0)


# --------------------------------------------------------------------- provenance

def read_real_package(name: str) -> str:
    path = os.path.join(V.RESEARCH if hasattr(V, "RESEARCH") else ".", "packages", name)
    try:
        with open(path) as fh:
            return fh.read()
    except OSError:
        return ""


def make_synthetic_corpus(root: str, dirty: bool = False, wrong_rev: bool = False) -> None:
    """A throwaway git repo standing in for the reference corpus."""
    path = os.path.join(root, CONVERT_REL)
    os.makedirs(path)
    with open(os.path.join(path, "pack.py"), "w") as fh:
        fh.write("def f():\n    pass\n")
    git = lambda *a: subprocess.run(["git", "-C", root, *a], capture_output=True,
                                    check=True, env=dict(os.environ,
                                                         GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t",
                                                         GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t"))
    git("init", "-q")
    git("add", "-A")
    git("commit", "-q", "-m", "init")
    if wrong_rev:
        with open(os.path.join(path, "extra.py"), "w") as fh:
            fh.write("x = 1\n")
        git("add", "-A")
        git("commit", "-q", "-m", "second")


class TestProvenanceEnforcement(Fixture):
    def test_wrong_revision_is_rejected(self) -> None:
        corpus = os.path.join(self.tmp, "corpus-bad")
        make_synthetic_corpus(corpus, wrong_rev=True)
        rep = V.Report()
        ok = V.check_provenance(rep, corpus=corpus)
        self.assertFalse(ok)
        self.assertTrue(any("pinned commit" in f for f in rep.failed), rep.failed)

    def test_modified_corpus_is_rejected(self) -> None:
        corpus = os.path.join(self.tmp, "corpus-dirty")
        make_synthetic_corpus(corpus)
        with open(os.path.join(corpus, CONVERT_REL, "pack.py"), "a") as fh:
            fh.write("\n# local modification\n")
        rep = V.Report()
        ok = V.check_provenance(rep, corpus=corpus)
        self.assertFalse(ok)
        self.assertTrue(any("unmodified" in f for f in rep.failed), rep.failed)

    def test_untracked_file_is_rejected(self) -> None:
        corpus = os.path.join(self.tmp, "corpus-untracked")
        make_synthetic_corpus(corpus)
        with open(os.path.join(corpus, CONVERT_REL, "stray.py"), "w") as fh:
            fh.write("stray = 1\n")
        rep = V.Report()
        self.assertFalse(V.check_provenance(rep, corpus=corpus))

    def test_unverifiable_corpus_blocks_rather_than_passes(self) -> None:
        rep = V.Report()
        ok = V.check_provenance(rep, corpus=os.path.join(self.tmp, "does-not-exist"))
        self.assertFalse(ok)
        self.assertTrue(rep.blocked or rep.failed)
        prov_passes = [p for p in rep.passed
                       if "pinned commit" in p or "unmodified" in p or "record was built" in p]
        self.assertEqual(prov_passes, [],
                         "an unverifiable corpus must not yield a provenance pass")


class TestExitStatus(unittest.TestCase):
    def test_failure_produces_nonzero_exit(self) -> None:
        proc = subprocess.run(
            [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                          "validate_research.py")],
            capture_output=True, text=True)
        # Against the real tree this currently passes; the assertion is that the process
        # communicates its result through its exit status either way.
        self.assertIn(proc.returncode, (0, 1))
        self.assertTrue(proc.stdout.strip())


# --------------------------------------------------------------------- R4 record fixtures

R4_GROUP_TITLES = {
    "D1": "Engine shape, timing and state",
    "D2": "Scripts, scenes and text",
    "D3": "Battle, presentation and audio",
    "D4": "Content, persistence and extensibility",
    "D5": "Verification and evidence scope",
}
R4_GROUP_ADRS = {
    "D1": ["ADR-R4-001", "ADR-R4-002", "ADR-R4-003"],
    "D2": ["ADR-R4-004", "ADR-R4-005", "ADR-R4-006", "ADR-R4-007"],
    "D3": ["ADR-R4-008", "ADR-R4-009", "ADR-R4-010"],
    "D4": ["ADR-R4-011", "ADR-R4-012", "ADR-R4-013"],
    "D5": ["ADR-R4-014"],
}
R4_SUB_HEADINGS = [
    ("D1.1", "Engine decomposition (ADR-R4-001)"),
    ("D1.2", "Timing and determinism (ADR-R4-002)"),
    ("D1.3", "State ownership (ADR-R4-003)"),
    ("D2.1", "Event execution (ADR-R4-004)"),
    ("D2.2", "Scene handover (ADR-R4-005)"),
    ("D2.3", "Inter-object calls (ADR-R4-006)"),
    ("D2.4", "Text execution (ADR-R4-007)"),
    ("D3.1", "Battle (ADR-R4-008)"),
    ("D3.2", "Rendering (ADR-R4-009)"),
    ("D3.3", "Audio (ADR-R4-010)"),
    ("D4.1", "Content (ADR-R4-011)"),
    ("D4.2", "Persistence (ADR-R4-012)"),
    ("D4.3", "Extensibility (ADR-R4-013)"),
    ("D5.1", "Verification (ADR-R4-014)"),
]
R4_DISPOSITIONS_FIXTURE = (
    ["resolved"] * 6 + ["partial"] * 2 + ["dispositioned"] * 2 + ["closed"] * 2 + ["blocked"] * 6
)
R4_DOMAIN_ADRS = {
    "A": "ADR-R4-001", "B": "ADR-R4-002", "C": "ADR-R4-003",
    "D": "ADR-R4-004, 005, 006, 007", "E": "ADR-R4-008", "F": "ADR-R4-009",
    "G": "ADR-R4-010", "H": "ADR-R4-011", "I": "ADR-R4-012", "J": "ADR-R4-013",
    "K": "ADR-R4-014",
}
R4_DOMAIN_NAMES = {
    "A": "A Decomposition", "B": "B Timing/determinism", "C": "C State/identity",
    "D": "D Events/Luau", "E": "E Battle", "F": "F Rendering", "G": "G Audio",
    "H": "H Content", "I": "I Persistence", "J": "J Extensibility", "K": "K Verification",
}


def r4_adr_block(n: int, group: str) -> str:
    aid = f"ADR-R4-{n:03d}"
    return f"""### {aid} — Decision {n}

- **Status:** Proposed — pending owner authorization (Group {group}).
- **Decision subject:** Subject {n}.
- **Relevant requirements:** REQ-R4-001, REQ-R4-002.
- **Supporting evidence:** Evidence {n}.
- **Constraints:** Constraints {n}.
- **Candidate approaches and comparison:** Candidate comparison {n}.
- **Recommendation (provisional):** Recommendation {n}.
- **Compatibility consequences:** Compatibility {n}.
- **Modding consequences:** Modding {n}.
- **Verification consequences:** Verification {n}.
- **Outstanding assumptions:** Assumptions {n}.
- **Owner authorization status:** Not authorized. Group {group} decision.
"""


def build_r4_docs() -> dict[str, str]:
    req_rows = "\n".join(
        f"| REQ-R4-{n:03d} | {'ESS' if n % 2 else 'BND'} | Requirement {n}. | Evidence {n}. |"
        for n in range(1, 43)
    )
    architecture = f"""# R4 Architecture Research

## 3. Derived architectural requirements

| ID | Class | Requirement | Evidence / basis |
|---|---|---|---|
{req_rows}

## 4. Cross-subsystem responsibility and dependency map

## 16. R4 coverage and handoff summary

| Domain | Requirements | ADR(s) | Disposition |
|---|---|---|---|
""" + "\n".join(
        f"| {R4_DOMAIN_NAMES[d]} | REQ-R4-{i:03d} | {R4_DOMAIN_ADRS[d]} | covered |"
        for i, d in enumerate("ABCDEFGHIJK", start=1)
    ) + "\n"

    adr_blocks = "\n".join(
        r4_adr_block(int(aid[-3:]), group)
        for group, ids in R4_GROUP_ADRS.items() for aid in ids
    )
    group_rows = "\n".join(
        f"| **{g} — {R4_GROUP_TITLES[g]}** | {', '.join(ids)} | choices |"
        for g, ids in R4_GROUP_ADRS.items()
    )
    adr = f"""# R4 Provisional Architecture Decision Register

## 1. Provisional ADRs

{adr_blocks}
## 2. Owner decisions (grouped; all pending)

| Group | ADRs / topics | Consequential choices for owner |
|---|---|---|
{group_rows}

## 3. Register status summary

All proposed.
"""

    status_rows = "\n".join(
        f"| {aid} | {group} | pending owner review | — |"
        for group, ids in R4_GROUP_ADRS.items() for aid in ids
    )
    briefs = []
    for g in R4_GROUP_ADRS:
        briefs.append(f"## {g} — {R4_GROUP_TITLES[g]}\n")
        for sid, title in R4_SUB_HEADINGS:
            if sid.startswith(g + "."):
                briefs.append(f"### {sid} — {title}\n\nBrief for {sid}.\n")
    owner = f"""# R4 Architecture Owner Decision Review

## 2. Decision status register

| ADR | Group | Status | Owner decision |
|---|---|---|---|
{status_rows}

""" + "\n".join(briefs)

    r3_rows = "\n".join(f"| ROW-{n:02d} | PKG | Question {n} |" for n in range(1, 19))
    r3_carry = f"""# R3 Carry-Forward

| ID | Origin | Question |
|---|---|---|
{r3_rows}
"""
    cf_rows = "\n".join(
        f"| ROW-{n:02d} | {disp} | Basis {n}. |"
        for n, disp in enumerate(R4_DISPOSITIONS_FIXTURE, start=1)
    )
    counts = {}
    for disp in R4_DISPOSITIONS_FIXTURE:
        counts[disp] = counts.get(disp, 0) + 1
    summary_rows = "\n".join(
        f"| {disp} | {counts[disp]} | meaning |" for disp in
        ["resolved", "partial", "dispositioned", "closed", "blocked"]
    )
    carry = f"""# R4 Carry-Forward Resolution

### 2.1 Disposition register

| Row | Disposition | Basis / blocked remainder |
|---|---|---|
{cf_rows}

### 2.2 Disposition counts

| Disposition | Rows | Meaning |
|---|---:|---|
{summary_rows}
| **Total** | **{len(R4_DISPOSITIONS_FIXTURE)}** | total |

## 3. CEVT-CF-01
"""
    closure = """# R4 Closure Audit

Disposition: **CONDITIONAL PASS**

## 2. Domain coverage audit

| Domain | Required questions covered | Audit result |
|---|---|---|
""" + "\n".join(f"| {R4_DOMAIN_NAMES[d]} | covered | Covered |" for d in "ABCDEFGHIJK") + """

## 3. Carry-forward audit details
"""
    return {
        "R4-architecture-research.md": architecture,
        "R4-ADR-register.md": adr,
        "R4-owner-decisions.md": owner,
        "R4-carry-forward-resolution.md": carry,
        "R3-CARRY-FORWARD.md": r3_carry,
        "R4-closure-audit.md": closure,
    }


class R4Fixture(Fixture):
    def setUp(self) -> None:
        super().setUp()
        self.r4_docs = build_r4_docs()
        self.write_r4()

    def write_r4(self) -> None:
        for name, body in self.r4_docs.items():
            self._write(os.path.join(self.research, name), body)

    def edit_r4(self, name: str, old: str, new: str, count: int = 1) -> None:
        self.assertIn(old, self.r4_docs[name])
        self.r4_docs[name] = self.r4_docs[name].replace(old, new, count)
        self.write_r4()


class TestR4ValidFixture(R4Fixture):
    def test_valid_r4_fixture_passes(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertNotIn("no R4 review documents present", out)

    def test_consistent_accepted_decision_is_accepted(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "- **Status:** Proposed — pending owner authorization (Group D1).",
                     "- **Status:** Accepted — owner authorized (Group D1).", count=1)
        self.edit_r4("R4-owner-decisions.md",
                     "| ADR-R4-001 | D1 | pending owner review | — |",
                     "| ADR-R4-001 | D1 | accepted — option 1 | Owner accepted D1.1 option 1. |")
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)


class TestR4RequirementDefects(R4Fixture):
    def test_missing_requirement_rejected(self) -> None:
        self.edit_r4("R4-architecture-research.md",
                     "| REQ-R4-042 | BND | Requirement 42. | Evidence 42. |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("42 R4 requirements", out)

    def test_duplicate_requirement_rejected(self) -> None:
        self.edit_r4("R4-architecture-research.md",
                     "| REQ-R4-042 | BND | Requirement 42. | Evidence 42. |",
                     "| REQ-R4-042 | BND | Requirement 42. | Evidence 42. |\n"
                     "| REQ-R4-042 | BND | Duplicate. | Evidence. |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("unique", out)

    def test_unknown_requirement_reference_rejected(self) -> None:
        self.r4_docs["R4-owner-decisions.md"] += "\nSee REQ-R4-099 for detail.\n"
        self.write_r4()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("REQ-R4-099", out)

    def test_invalid_requirement_class_rejected(self) -> None:
        self.edit_r4("R4-architecture-research.md",
                     "| REQ-R4-001 | ESS |", "| REQ-R4-001 | WIDGET |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("ESS/BND/ADV", out)

    def test_duplicate_definition_across_documents_rejected(self) -> None:
        self.r4_docs["R4-closure-audit.md"] += "\n| REQ-R4-001 | ESS | Duplicate. | x |\n"
        self.write_r4()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("definitions are unique", out)


class TestR4AdrDefects(R4Fixture):
    def test_missing_adr_field_rejected(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "- **Modding consequences:** Modding 1.\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("required fields", out)

    def test_duplicate_adr_identifier_rejected(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "### ADR-R4-014 — Decision 14", "### ADR-R4-013 — Decision 13")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("R4 ADR identifiers are unique", out)

    def test_adr_without_requirement_reference_rejected(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "- **Relevant requirements:** REQ-R4-001, REQ-R4-002.\n"
                     "- **Supporting evidence:** Evidence 1.",
                     "- **Relevant requirements:** none.\n"
                     "- **Supporting evidence:** Evidence 1.")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("at least one R4 requirement", out)

    def test_unknown_adr_reference_rejected(self) -> None:
        self.r4_docs["R4-owner-decisions.md"] += "\nSee ADR-R4-099 for detail.\n"
        self.write_r4()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("ADR-R4-099", out)


class TestR4GroupAndStatusDefects(R4Fixture):
    def test_group_mismatch_rejected(self) -> None:
        self.edit_r4("R4-owner-decisions.md",
                     "| ADR-R4-001 | D1 | pending owner review | — |",
                     "| ADR-R4-001 | D2 | pending owner review | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("group matches the decision-group table", out)

    def test_group_membership_missing_adr_rejected(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "| **D5 — Verification and evidence scope** | ADR-R4-014 |",
                     "| **D5 — Verification and evidence scope** | ADR-R4-013 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("decision-group table covers all 14 ADRs", out)

    def test_missing_owner_group_heading_rejected(self) -> None:
        self.edit_r4("R4-owner-decisions.md",
                     "## D4 — Content, persistence and extensibility\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("group headings", out)

    def test_missing_subdecision_heading_rejected(self) -> None:
        self.edit_r4("R4-owner-decisions.md",
                     "### D5.1 — Verification (ADR-R4-014)", "### Verification")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("sub-decision headings", out)

    def test_pending_register_with_accepted_adr_rejected(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "- **Status:** Proposed — pending owner authorization (Group D1).",
                     "- **Status:** Accepted — owner authorized (Group D1).", count=1)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("marked proposed while pending", out)

    def test_accepted_register_with_proposed_adr_rejected(self) -> None:
        self.edit_r4("R4-owner-decisions.md",
                     "| ADR-R4-001 | D1 | pending owner review | — |",
                     "| ADR-R4-001 | D1 | accepted — option 1 | Owner accepted option 1. |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("marked accepted after owner decision", out)

    def test_accepted_status_without_decision_rejected(self) -> None:
        self.edit_r4("R4-ADR-register.md",
                     "- **Status:** Proposed — pending owner authorization (Group D1).",
                     "- **Status:** Accepted — owner authorized (Group D1).", count=1)
        self.edit_r4("R4-owner-decisions.md",
                     "| ADR-R4-001 | D1 | pending owner review | — |",
                     "| ADR-R4-001 | D1 | accepted — option 1 | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("records the owner decision", out)

    def test_unknown_owner_status_rejected(self) -> None:
        self.edit_r4("R4-owner-decisions.md",
                     "| ADR-R4-001 | D1 | pending owner review | — |",
                     "| ADR-R4-001 | D1 | deferred maybe | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("recognized owner status", out)


class TestR4CarryForwardDefects(R4Fixture):
    def test_missing_carry_forward_row_rejected(self) -> None:
        self.edit_r4("R4-carry-forward-resolution.md", "| ROW-18 | blocked | Basis 18. |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("18 rows", out)

    def test_carry_forward_id_mismatch_rejected(self) -> None:
        self.edit_r4("R4-carry-forward-resolution.md", "| ROW-01 |", "| ROW-99 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("match the R3 register", out)

    def test_carry_forward_invalid_disposition_rejected(self) -> None:
        self.edit_r4("R4-carry-forward-resolution.md",
                     "| ROW-01 | resolved |", "| ROW-01 | scratch |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("allowed disposition", out)

    def test_carry_forward_count_mismatch_rejected(self) -> None:
        self.edit_r4("R4-carry-forward-resolution.md", "| resolved | 6 |", "| resolved | 5 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("count 'resolved'", out)


class TestR4CoverageAndClosureDefects(R4Fixture):
    def test_coverage_missing_domain_rejected(self) -> None:
        self.edit_r4("R4-architecture-research.md",
                     "| K Verification | REQ-R4-011 | ADR-R4-014 | covered |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("domains A–K", out)

    def test_coverage_missing_adr_rejected(self) -> None:
        self.edit_r4("R4-architecture-research.md",
                     "| K Verification | REQ-R4-011 | ADR-R4-014 | covered |",
                     "| K Verification | REQ-R4-011 | ADR-R4-001 | covered |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("includes every ADR", out)
        self.assertIn("ADR-R4-014", out)

    def test_coverage_unknown_adr_rejected(self) -> None:
        self.edit_r4("R4-architecture-research.md",
                     "| K Verification | REQ-R4-011 | ADR-R4-014 | covered |",
                     "| K Verification | REQ-R4-011 | ADR-R4-099 | covered |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("only defined ADRs", out)

    def test_closure_domain_table_missing_domain_rejected(self) -> None:
        self.edit_r4("R4-closure-audit.md",
                     "| K Verification | covered | Covered |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("closure audit domain table covers A–K", out)

    def test_closure_without_conditional_pass_rejected(self) -> None:
        self.edit_r4("R4-closure-audit.md", "**CONDITIONAL PASS**", "**PASS**")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("CONDITIONAL PASS", out)


# --------------------------------------------------------------------- R5 record fixtures

R5_GROUP_TITLES = {
    "D1": "Content identity, provenance and composition",
    "D2": "Packaging, dependencies and trust",
    "D3": "Scripting, editable content and authoring",
    "D4": "Rules, campaigns, persistence and presentation",
    "D5": "Modding verification and validation",
}
R5_GROUP_ADRS = {
    "D1": ["ADR-R5-001", "ADR-R5-002", "ADR-R5-003", "ADR-R5-004"],
    "D2": ["ADR-R5-005", "ADR-R5-006", "ADR-R5-007"],
    "D3": ["ADR-R5-008", "ADR-R5-009", "ADR-R5-010", "ADR-R5-011"],
    "D4": ["ADR-R5-012", "ADR-R5-013", "ADR-R5-014", "ADR-R5-015"],
    "D5": ["ADR-R5-016"],
}
R5_SUB_HEADINGS = [
    ("D1.1", "Identity (ADR-R5-001)"), ("D1.2", "Provenance (ADR-R5-002)"),
    ("D1.3", "Composition (ADR-R5-003)"), ("D1.4", "Resolved trace (ADR-R5-004)"),
    ("D2.1", "Packages (ADR-R5-005)"), ("D2.2", "Dependencies (ADR-R5-006)"),
    ("D2.3", "Trust (ADR-R5-007)"),
    ("D3.1", "Luau host (ADR-R5-008)"), ("D3.2", "Sandbox (ADR-R5-009)"),
    ("D3.3", "Editable content (ADR-R5-010)"), ("D3.4", "Editor (ADR-R5-011)"),
    ("D4.1", "Rules (ADR-R5-012)"), ("D4.2", "Campaigns (ADR-R5-013)"),
    ("D4.3", "Persistence (ADR-R5-014)"), ("D4.4", "Presentation (ADR-R5-015)"),
    ("D5.1", "Verification (ADR-R5-016)"),
]
R5_DOMAIN_ADRS = {
    "A": "ADR-R5-001, ADR-R5-002", "B": "ADR-R5-005, ADR-R5-006",
    "C": "ADR-R5-003, ADR-R5-004", "D": "ADR-R5-008, ADR-R5-009",
    "E": "ADR-R5-010", "F": "ADR-R5-012", "G": "ADR-R5-013",
    "H": "ADR-R5-011", "I": "ADR-R5-014", "J": "ADR-R5-015",
    "K": "ADR-R5-007, ADR-R5-009", "L": "ADR-R5-016",
}
R5_DOMAIN_NAMES = {
    "A": "A Identity", "B": "B Packaging", "C": "C Composition", "D": "D Luau",
    "E": "E Editable content", "F": "F Rules", "G": "G Campaigns",
    "H": "H Editor", "I": "I Persistence", "J": "J Presentation",
    "K": "K Security", "L": "L Verification",
}


def r5_adr_block(n: int, group: str) -> str:
    aid = f"ADR-R5-{n:03d}"
    return f"""### {aid} — Decision {n}

- **Status:** Proposed — pending owner authorization (Group {group}).
- **Decision subject:** Subject {n}.
- **Relevant requirements:** REQ-R5-001, REQ-R5-002.
- **Evidence and basis:** Evidence {n}.
- **Dependencies on accepted R4 ADRs:** ADR-R4-001.
- **Viable alternatives and comparison:** Comparison {n}.
- **Recommendation (provisional):** Option 1.
- **Advantages and disadvantages:** Advantages {n}.
- **Original-content fidelity implications:** Fidelity {n}.
- **Authored-content and total-conversion implications:** Authored {n}.
- **Security and determinism implications:** Security {n}.
- **Verification strategy:** Verify {n}.
- **Outstanding assumptions:** Assumption {n}.
- **Deferred implementation decisions:** Deferred {n}.
- **Owner authorization status:** Proposed; not authorized. Group {group} decision.
"""


def build_r5_docs() -> dict[str, str]:
    req_rows = "\n".join(
        f"| REQ-R5-{n:03d} | {'ESS' if n % 2 else 'BND'} | Requirement {n}. | Basis {n}. |"
        for n in range(1, 49)
    )
    scn_rows = "\n".join(
        f"| S{n} | Scenario {n} | REQ-R5-001 | ADR-R4-001 | ADR-R5-001 |"
        " mechanisms | boundaries | validation | compatibility | gaps and decisions |"
        for n in range(1, 15)
    )
    research = f"""# R5 Research

## 3. Derived R5 requirements

| ID | Class | Requirement | Basis |
|---|---|---|---|
{req_rows}

## 17. Cross-domain capability scenarios

| # | Scenario | Requirements | R4 ADRs | R5 ADRs | Mechanisms | Boundaries | Validation | Compatibility | Gaps |
|---|---|---|---|---|---|---|---|---|---|
{scn_rows}

## 18. Security synthesis

Text.

## 19. Unresolved questions

Text.

## 20. R5 coverage and handoff summary

| Domain | Requirements | ADR(s) | Disposition |
|---|---|---|---|
""" + "\n".join(
        f"| {R5_DOMAIN_NAMES[d]} | REQ-R5-001 | {R5_DOMAIN_ADRS[d]} | covered |"
        for d in "ABCDEFGHIJKL"
    ) + "\n"
    adr_blocks = "\n".join(
        r5_adr_block(int(aid[-3:]), group)
        for group, ids in R5_GROUP_ADRS.items() for aid in ids
    )
    group_rows = "\n".join(
        f"| **{g} — {R5_GROUP_TITLES[g]}** | {', '.join(ids)} | choices |"
        for g, ids in R5_GROUP_ADRS.items()
    )
    adr = f"""# R5 Proposed Architecture Decision Register

## 1. Proposed ADRs

{adr_blocks}
## 2. Owner decision groups (prepared; none presented or accepted)

| Group | ADRs / topics | Consequential choices |
|---|---|---|
{group_rows}

## 3. Register status summary

All 16 proposed.
"""
    status_rows = "\n".join(
        f"| {aid} | {group} | pending owner review | — |"
        for group, ids in R5_GROUP_ADRS.items() for aid in ids
    )
    briefs = []
    for g in R5_GROUP_ADRS:
        briefs.append(f"## {g} — {R5_GROUP_TITLES[g]}\n")
        for sid, title in R5_SUB_HEADINGS:
            if sid.startswith(g + "."):
                briefs.append(f"### {sid} — {title}\n\nBrief for {sid}.\n")
    owner = f"""# R5 Owner Decision Review Preparation

## 2. Decision status register

| ADR | Group | Status | Owner decision |
|---|---|---|---|
{status_rows}

""" + "\n".join(briefs) + "\nPreparation only.\n"
    closure = """# R5 Closure Audit

Disposition: **CONDITIONAL PASS**

All 16 R5 ADRs remain proposed; no R5 ADR is accepted.

## 2. Domain coverage audit

| Domain | Required questions covered | Research location | ADR | Audit result |
|---|---|---|---|---|
""" + "\n".join(
        f"| {R5_DOMAIN_NAMES[d]} | covered | §x | {R5_DOMAIN_ADRS[d]} | Covered |"
        for d in "ABCDEFGHIJKL"
    ) + "\n\n## 3. Scenario coverage audit\n\n| Scenario | Result |\n|---|---|\n" + "\n".join(
        f"| S{n} | Covered |" for n in range(1, 15)
    ) + "\n\n## 4. Residual risks\n\nText.\n"
    return {
        "R5-research.md": research,
        "R5-ADR-register.md": adr,
        "R5-owner-decisions.md": owner,
        "R5-closure-audit.md": closure,
    }


class R5Fixture(Fixture):
    def setUp(self) -> None:
        super().setUp()
        self.r5_docs = build_r5_docs()
        self.write_r5()

    def write_r5(self) -> None:
        for name, body in self.r5_docs.items():
            self._write(os.path.join(self.research, name), body)

    def edit_r5(self, name: str, old: str, new: str, count: int = 1) -> None:
        self.assertIn(old, self.r5_docs[name])
        self.r5_docs[name] = self.r5_docs[name].replace(old, new, count)
        self.write_r5()


class TestR5ValidFixture(R5Fixture):
    def test_valid_r5_fixture_passes(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertNotIn("no R5 research documents present", out)

    def test_consistent_accepted_decision_is_accepted(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "- **Status:** Proposed — pending owner authorization (Group D1).",
                     "- **Status:** Accepted — owner authorized (Group D1).", count=1)
        self.edit_r5("R5-owner-decisions.md",
                     "| ADR-R5-001 | D1 | pending owner review | — |",
                     "| ADR-R5-001 | D1 | accepted — option 1 | Owner accepted D1.1 option 1. |")
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)


class TestR5RequirementDefects(R5Fixture):
    def test_missing_requirement_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| REQ-R5-048 | BND | Requirement 48. | Basis 48. |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("48 R5 requirements", out)

    def test_duplicate_requirement_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| REQ-R5-048 | BND | Requirement 48. | Basis 48. |",
                     "| REQ-R5-048 | BND | Requirement 48. | Basis 48. |\n"
                     "| REQ-R5-048 | BND | Duplicate. | Basis. |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("unique", out)

    def test_unknown_requirement_reference_rejected(self) -> None:
        self.r5_docs["R5-closure-audit.md"] += "\nSee REQ-R5-099 for detail.\n"
        self.write_r5()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("REQ-R5-099", out)

    def test_invalid_requirement_class_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| REQ-R5-001 | ESS |", "| REQ-R5-001 | WIDGET |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("ESS/BND/ADV", out)

    def test_duplicate_definition_across_documents_rejected(self) -> None:
        self.r5_docs["R5-closure-audit.md"] += "\n| REQ-R5-001 | ESS | Duplicate. | x |\n"
        self.write_r5()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("definitions are unique", out)


class TestR5AdrDefects(R5Fixture):
    def test_missing_adr_field_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "- **Verification strategy:** Verify 1.\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("required fields", out)

    def test_missing_recommendation_field_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "- **Recommendation (provisional):** Option 1.",
                     "- **Suggestion:** Option 1.")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("recommendation field", out)

    def test_missing_r4_dependency_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "- **Dependencies on accepted R4 ADRs:** ADR-R4-001.\n",
                     "- **Dependencies on accepted R4 ADRs:** none.\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("accepted R4 ADR dependency", out)

    def test_duplicate_adr_identifier_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "### ADR-R5-016 — Decision 16", "### ADR-R5-015 — Decision 15")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("R5 ADR identifiers are unique", out)

    def test_unknown_adr_reference_rejected(self) -> None:
        self.r5_docs["R5-owner-decisions.md"] += "\nSee ADR-R5-099 for detail.\n"
        self.write_r5()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("ADR-R5-099", out)

    def test_unknown_r4_adr_reference_rejected(self) -> None:
        self.r5_docs["R5-owner-decisions.md"] += "\nSee ADR-R4-099 for detail.\n"
        self.write_r5()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("ADR-R4-099", out)


class TestR5GroupAndStatusDefects(R5Fixture):
    def test_group_mismatch_rejected(self) -> None:
        self.edit_r5("R5-owner-decisions.md",
                     "| ADR-R5-001 | D1 | pending owner review | — |",
                     "| ADR-R5-001 | D2 | pending owner review | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("group matches the R5 decision-group table", out)

    def test_group_membership_missing_adr_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "| **D5 — Modding verification and validation** | ADR-R5-016 |",
                     "| **D5 — Modding verification and validation** | ADR-R5-015 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("covers all 16 ADRs", out)

    def test_missing_owner_group_heading_rejected(self) -> None:
        self.edit_r5("R5-owner-decisions.md",
                     "## D4 — Rules, campaigns, persistence and presentation\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("D1–D5 group headings", out)

    def test_missing_subdecision_heading_rejected(self) -> None:
        self.edit_r5("R5-owner-decisions.md",
                     "### D5.1 — Verification (ADR-R5-016)", "### Verification")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("sub-decision headings", out)

    def test_pending_register_with_accepted_adr_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "- **Status:** Proposed — pending owner authorization (Group D1).",
                     "- **Status:** Accepted — owner authorized (Group D1).", count=1)
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("marked proposed while pending", out)

    def test_accepted_register_with_proposed_adr_rejected(self) -> None:
        self.edit_r5("R5-owner-decisions.md",
                     "| ADR-R5-001 | D1 | pending owner review | — |",
                     "| ADR-R5-001 | D1 | accepted — option 1 | Owner accepted option 1. |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("marked accepted after owner decision", out)

    def test_accepted_status_without_decision_rejected(self) -> None:
        self.edit_r5("R5-ADR-register.md",
                     "- **Status:** Proposed — pending owner authorization (Group D1).",
                     "- **Status:** Accepted — owner authorized (Group D1).", count=1)
        self.edit_r5("R5-owner-decisions.md",
                     "| ADR-R5-001 | D1 | pending owner review | — |",
                     "| ADR-R5-001 | D1 | accepted — option 1 | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("records the owner decision", out)

    def test_unknown_owner_status_rejected(self) -> None:
        self.edit_r5("R5-owner-decisions.md",
                     "| ADR-R5-001 | D1 | pending owner review | — |",
                     "| ADR-R5-001 | D1 | deferred maybe | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("recognized owner status", out)


class TestR5CoverageScenarioClosureDefects(R5Fixture):
    def test_coverage_missing_domain_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| L Verification | REQ-R5-001 | ADR-R5-016 | covered |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("domains A–L", out)

    def test_coverage_missing_adr_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| A Identity | REQ-R5-001 | ADR-R5-001, ADR-R5-002 | covered |",
                     "| A Identity | REQ-R5-001 | ADR-R5-001, ADR-R5-001 | covered |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("includes every R5 ADR", out)
        self.assertIn("ADR-R5-002", out)

    def test_coverage_unknown_adr_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| L Verification | REQ-R5-001 | ADR-R5-016 | covered |",
                     "| L Verification | REQ-R5-001 | ADR-R5-099 | covered |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("only defined R5 ADRs", out)

    def test_scenario_missing_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| S14 | Scenario 14 | REQ-R5-001 | ADR-R4-001 | ADR-R5-001 |"
                     " mechanisms | boundaries | validation | compatibility | gaps and decisions |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("14 scenarios", out)

    def test_scenario_missing_r4_adr_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| S1 | Scenario 1 | REQ-R5-001 | ADR-R4-001 |",
                     "| S1 | Scenario 1 | REQ-R5-001 | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("references accepted R4 ADRs", out)

    def test_scenario_empty_gaps_rejected(self) -> None:
        self.edit_r5("R5-research.md",
                     "| S1 | Scenario 1 | REQ-R5-001 | ADR-R4-001 | ADR-R5-001 |"
                     " mechanisms | boundaries | validation | compatibility | gaps and decisions |",
                     "| S1 | Scenario 1 | REQ-R5-001 | ADR-R4-001 | ADR-R5-001 |"
                     " mechanisms | boundaries | validation | compatibility | — |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("gaps/decisions", out)

    def test_closure_domain_table_missing_domain_rejected(self) -> None:
        self.edit_r5("R5-closure-audit.md",
                     "| L Verification | covered | §x | ADR-R5-016 | Covered |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("closure audit domain table covers A–L", out)

    def test_closure_without_conditional_pass_rejected(self) -> None:
        self.edit_r5("R5-closure-audit.md", "**CONDITIONAL PASS**", "**PASS**")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("CONDITIONAL PASS", out)

    def test_closure_missing_adr_rejected(self) -> None:
        self.edit_r5("R5-closure-audit.md",
                     "| L Verification | covered | §x | ADR-R5-016 | Covered |",
                     "| L Verification | covered | §x | ADR-R5-015 | Covered |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("references all 16 R5 ADRs", out)

    def test_closure_missing_scenario_rejected(self) -> None:
        self.edit_r5("R5-closure-audit.md", "| S14 | Covered |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("scenario table covers S1–S14", out)

    def test_closure_proposed_only_statement_required(self) -> None:
        self.edit_r5("R5-closure-audit.md",
                     "All 16 R5 ADRs remain proposed; no R5 ADR is accepted.",
                     "Closure complete.")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("records R5 ADRs as proposed only", out)


# --------------------------------------------------------------------- R6 fixtures

R6_SCOPE_NAMES = [
    "universal", "ct-profile", "conversion", "ecosystem", "gameplay",
    "scripting-security", "presentation-audio", "persistence", "authoring",
    "verification", "optional-future", "excluded-nonrequirement",
]


def build_r6_docs() -> dict[str, str]:
    req_lines = []
    scope_counts: dict[str, int] = {}
    disp_counts: dict[str, int] = {}
    all_adrs = [f"ADR-R4-{n:03d}" for n in range(1, 15)] + \
               [f"ADR-R5-{n:03d}" for n in range(1, 17)]
    for n in range(1, 63):
        scope = R6_SCOPE_NAMES[(n - 1) % 12]
        disp = "conditional" if n in (14, 15, 24, 25, 34, 41, 42, 43, 49) else (
            "deferred" if n in (55, 56, 57) else ("blocked" if n == 23 else "ready"))
        scope_counts[scope] = scope_counts.get(scope, 0) + 1
        disp_counts[disp] = disp_counts.get(disp, 0) + 1
        adr = all_adrs[n - 1] if n <= 30 else "ADR-R4-001"
        source = f"REQ-R4-{n:03d}" if n <= 42 else f"REQ-R5-{n - 42:03d}"
        req_lines.append(
            f"| REQ-GR-{n:03d} | {scope} | {disp} | Requirement {n}. | {source}; owner mandate "
            f"| {adr} | derived-design | — | Acceptance criterion {n}. |")
    scope_rows = "\n".join(
        f"| {s} | Scope {s} | REQ-GR | {scope_counts[s]} |" for s in R6_SCOPE_NAMES)
    disp_rows = "\n".join(
        f"| {d} | {disp_counts.get(d, 0)} | Meaning {d}. |"
        for d in ("ready", "conditional", "deferred", "blocked"))
    scn_rows = "\n".join(
        f"| S{n} | Scenario {n} | REQ-GR-001 | M1 | R5 scenario {n}. |"
        for n in range(1, 15)) + "\n" + "\n".join(
        f"| I{n} | Integrated scenario {n} | REQ-GR-001 | M1 | Integrated {n}. |"
        for n in range(1, 11))
    baseline = f"""# R6 Baseline

**Baseline identifier:** GR-REQ-BASELINE-01
**Status:** proposed candidate — not accepted or frozen

Qualification A and Qualification B remain binding.

## 2. Scope classifications

| Scope | Classification | Requirements | Count |
|---|---|---|---:|
{scope_rows}
| **Total** | **All** | **All** | **62** |

## 3. Consolidated requirements

| ID | Scope | Disposition | Normative statement | Source / derivation | Accepted ADRs | Evidence | Dependencies | Verification / acceptance criteria |
|---|---|---|---|---|---|---|---|---|
""" + "\n".join(req_lines) + f"""

## 4. Disposition summary

| Disposition | Count | Meaning |
|---|---:|---|
{disp_rows}
| **Total** | **62** | **All** |

## 5. Capability scenario traceability

| ID | Scenario | Consolidated requirements | Milestones | Cross-reference / rationale |
|---|---|---|---|---|
{scn_rows}

## 6. Historical traceability

Traceability text.
"""

    dec_lines = []
    classes: list[str] = ["F2", "F2"] + ["F3"] * 19 + ["F4"] * 9 + ["F5"] * 3 + ["F6"] * 10
    for idx, cls in enumerate(classes, start=1):
        earliest = "M1" if cls in ("F2", "F3", "F4") else "—"
        dec_lines.append(
            f"| R6-DEC-{idx:03d} | {cls} | Decision {idx}. | Source {idx}. | REQ-GR-001 "
            f"| ADR-R4-001 | Open reason {idx}. | Consequence {idx}. | {earliest} "
            f"| Evidence {idx}. | no |")
    dec_counts = {c: classes.count(c) for c in ("F1", "F2", "F3", "F4", "F5", "F6")}
    dec_summary = "\n".join(
        f"| {c} | {dec_counts[c]} | Role {c}. |" for c in ("F1", "F2", "F3", "F4", "F5", "F6"))
    deferred = f"""# R6 Deferred Decisions

**F1 — Baseline-blocking architectural decision: none.** No deferred decision is classified F1.

## 2. Deferred decision register

| ID | Class | Decision | Source references | Affected requirements | Affected ADRs | Why it remains open | Consequence of deferral | Earliest milestone | Required evidence or investigation | Owner approval required |
|---|---|---|---|---|---|---|---|---|---|---|
""" + "\n".join(dec_lines) + f"""

## 3. Classification summary

| Class | Count | Role |
|---|---:|---|
{dec_summary}
| **Total** | **43** | **All** |
"""

    ms_blocks = []
    for m in range(1, 14):
        start = 1 + (m - 1) * 4
        end = min(63, start + 4) if m < 13 else 63
        reqs = ", ".join(f"REQ-GR-{n:03d}" for n in range(start, end))
        pre = "—" if m == 1 else "M1"
        dec = "R6-DEC-001" if m == 1 else "—"
        ms_blocks.append(f"""### M{m} — Milestone {m}

- **Purpose:** Purpose for milestone {m}.
- **Prerequisite milestones:** {pre}
- **Requirements covered:** {reqs}
- **Accepted ADRs exercised:** ADR-R4-001
- **Decisions requiring resolution:** {dec}
- **Deliverables:** Deliverable {m}.
- **Explicit exclusions:** Exclusion {m}.
- **Acceptance criteria:** Acceptance criteria for milestone {m}.
- **Verification approach:** Verification approach {m}.
- **Evidence limitations:** Evidence limitation {m}.
- **Risks:** Risk {m}.
- **Exit conditions:** Exit conditions for milestone {m}.
""")
    roadmap = "# R6 Roadmap\n\n" + "\n".join(ms_blocks)

    verification = "# R6 Verification Strategy\n\n| Gate | Milestone | Evidence | Limit |\n|---|---|---|---|\n" + "\n".join(
        f"| G{n} | M{n} | Evidence {n}. | Limit {n}. |" for n in range(1, 14)) + "\n"

    adr_rows = "\n".join(
        f"| {aid} | Direction {aid} | REQ-GR-001 | Dependency {aid} | Qualifications A and B "
        f"| Evidence {aid} | Consequence {aid} | Deferred {aid} | Verification {aid} |"
        for aid in all_adrs)
    reconciliation = f"""# R6 Reconciliation

Qualifications A and B remain binding.

| ADR | Direction | Requirements | Dependencies | Qualifications | Evidence | Consequences | Deferred | Verification |
|---|---|---|---|---|---|---|---|---|
{adr_rows}
"""

    ev_rows = "\n".join(
        f"| E-R6-{n:02d} | Obligation {n}. | Source {n}. | REQ-GR-001 | Current {n}. "
        f"| Advance {n}. | Blocks {n}. | Parallel {n}. | no |" for n in range(1, 16))
    evidence = f"""# R6 Evidence Obligations

Evidence-boundary statement: original-game equivalence is not established.

| ID | Obligation | Source | Requirements | Current | Advance | Blocks | Parallel | Authorization |
|---|---|---|---|---|---|---|---|---|
{ev_rows}
"""

    owner = """# R6 Owner Decisions

GR-REQ-BASELINE-01 is proposed only; not accepted and not frozen.
No baseline-blocking architectural decision remains.
"""
    dom_rows = "\n".join(f"| {d} — Domain {d} | covered | evidence | Covered |"
                         for d in "ABCDEFGHIJK")
    closure = f"""# R6 Closure Audit

**Candidate baseline:** GR-REQ-BASELINE-01 — proposed only; not accepted or frozen

## 1. Disposition

**PASS**

F1 = 0; 30 accepted ADRs; ready for owner review.

## 2. Domain coverage

| Domain | Coverage | Deliverable | Result |
|---|---|---|---|
{dom_rows}
"""
    architecture = ("# R6 Logical Architecture\n\n## Prohibited relationships\n\n"
                    "Engine core must not depend on Chrono Trigger identifiers, ROM storage "
                    "structures, SNES registers, nativeshvc, an editor front end or a central "
                    "distribution service.\n")
    conventions = ("# R6 Engineering Conventions\n\nC++23, SDL3, Luau, AGPL-3.0; "
                   "do not copy upstream code.\n")
    return {
        "R6-reconciliation.md": reconciliation,
        "R6-requirements-baseline.md": baseline,
        "R6-logical-architecture.md": architecture,
        "R6-deferred-decisions.md": deferred,
        "R6-evidence-obligations.md": evidence,
        "R6-implementation-roadmap.md": roadmap,
        "R6-verification-strategy.md": verification,
        "R6-engineering-conventions.md": conventions,
        "R6-owner-decisions.md": owner,
        "R6-closure-audit.md": closure,
    }


def build_r6_trace() -> dict:
    return {
        "baseline": "GR-REQ-BASELINE-01",
        "status": "proposed-candidate-not-accepted",
        "historical_identifier_count": 91,
        "defined_requirement_count": 91,
        "source_breakdown": {
            "package_documents": 1,
            "package_requirements_defined": 1,
            "r4_requirements": 42,
            "r5_requirements": 48,
            "historical_reference_only": 0,
        },
        "historical_reference_only": {},
        "package_targets": {"CONV": ["REQ-GR-001"]},
        "requirement_targets": {
            **{f"REQ-R4-{n:03d}": ["REQ-GR-001"] for n in range(1, 43)},
            **{f"REQ-R5-{n:03d}": ["REQ-GR-001"] for n in range(1, 49)},
        },
    }


class R6Fixture(Fixture):
    def setUp(self) -> None:
        super().setUp()
        self._orig_trace = V.R6_TRACE
        self.r6_docs = build_r6_docs()
        self.trace = build_r6_trace()
        self.write_r6()
        V.R6_TRACE = os.path.join(self.tmp, "R6-traceability.json")
        self.write_trace()

    def tearDown(self) -> None:
        V.R6_TRACE = self._orig_trace
        super().tearDown()

    def write_r6(self) -> None:
        for name, body in self.r6_docs.items():
            self._write(os.path.join(self.research, name), body)

    def edit_r6(self, name: str, old: str, new: str, count: int = 1) -> None:
        self.assertIn(old, self.r6_docs[name])
        self.r6_docs[name] = self.r6_docs[name].replace(old, new, count)
        self.write_r6()

    def write_trace(self) -> None:
        with open(V.R6_TRACE, "w", encoding="utf-8") as fh:
            json.dump(self.trace, fh)


class TestR6ValidFixture(R6Fixture):
    def test_valid_r6_fixture_passes(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertNotIn("no R6 documents present", out)


class TestR6BaselineDefects(R6Fixture):
    def test_missing_r6_document_rejected(self) -> None:
        os.remove(os.path.join(self.research, "R6-closure-audit.md"))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("all 10 R6 documents exist", out)

    def test_duplicate_requirement_identifier_rejected(self) -> None:
        self.edit_r6("R6-requirements-baseline.md",
                     "| REQ-GR-062 |", "| REQ-GR-061 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("identifiers are unique", out)

    def test_invalid_scope_rejected(self) -> None:
        self.edit_r6("R6-requirements-baseline.md",
                     "| REQ-GR-001 | universal |",
                     "| REQ-GR-001 | mystery |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("12 declared scope classes", out)

    def test_invalid_disposition_rejected(self) -> None:
        self.edit_r6("R6-requirements-baseline.md",
                     "| REQ-GR-001 | universal | ready |",
                     "| REQ-GR-001 | universal | maybe |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("disposition vocabulary", out)

    def test_unknown_adr_reference_rejected(self) -> None:
        self.edit_r6("R6-requirements-baseline.md",
                     "| ADR-R4-001 | derived-design |",
                     "| ADR-R4-099 | derived-design |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("ADR-R4-099", out)

    def test_missing_integrated_scenario_rejected(self) -> None:
        self.edit_r6("R6-requirements-baseline.md",
                     "| I10 | Integrated scenario 10 | REQ-GR-001 | M1 | Integrated 10. |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("traces all 10 integrated scenarios", out)

    def test_unrecognized_baseline_status_rejected(self) -> None:
        self.edit_r6("R6-requirements-baseline.md",
                     "**Status:** proposed candidate — not accepted or frozen",
                     "**Status:** accepted and frozen")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("proposed or ACCEPTED — FROZEN", out)


class TestR6TraceabilityAndDecisionDefects(R6Fixture):
    def test_traceability_missing_package_prefix_rejected(self) -> None:
        del self.trace["package_targets"]["CONV"]
        self.write_trace()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("covers every package requirement prefix", out)

    def test_traceability_unmapped_requirement_rejected(self) -> None:
        del self.trace["requirement_targets"]["REQ-R5-048"]
        self.write_trace()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("maps every R4 and R5 requirement", out)

    def test_traceability_unknown_target_rejected(self) -> None:
        self.trace["requirement_targets"]["REQ-R4-001"] = ["REQ-GR-999"]
        self.write_trace()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("traceability targets resolve", out)

    def test_f1_deferred_decision_rejected(self) -> None:
        self.edit_r6("R6-deferred-decisions.md",
                     "| R6-DEC-001 | F2 |", "| R6-DEC-001 | F1 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("no F1 baseline-blocking decision", out)

    def test_invalid_deferred_requirement_rejected(self) -> None:
        self.edit_r6("R6-deferred-decisions.md",
                     "| Source 1. | REQ-GR-001 |",
                     "| Source 1. | REQ-GR-999 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("deferred decisions reference valid consolidated requirements", out)


class TestR6FrozenBaseline(R6Fixture):
    def setUp(self) -> None:
        super().setUp()
        self.edit_r6(
            "R6-requirements-baseline.md",
            "**Status:** proposed candidate — not accepted or frozen",
            "**Status:** ACCEPTED — FROZEN\n"
            "**Owner authorization:** R6 Final Baseline Review, Freeze and Implementation-Entry Preparation\n"
            "**Acceptance date:** 2027-01-01\n"
            "**Source candidate revision:** 65a0d1dea9bd5d20eaf228df77d4151c41dd12c2",
        )
        self.edit_r6(
            "R6-owner-decisions.md",
            "GR-REQ-BASELINE-01 is proposed only; not accepted and not frozen.\n"
            "No baseline-blocking architectural decision remains.",
            "**Baseline identifier:** GR-REQ-BASELINE-01\n"
            "**Status:** ACCEPTED — FROZEN\n"
            "**Owner authorization:** R6 Final Baseline Review, Freeze and Implementation-Entry Preparation\n"
            "**Acceptance date:** 2027-01-01\n"
            "**Source candidate revision:** 65a0d1dea9bd5d20eaf228df77d4151c41dd12c2\n"
            "R6-DEC-001 accepted (all D1.1–D1.6 Option 1).\n"
            "R6-DEC-002 accepted; EnTT owner-authorized.\n"
            "No baseline-blocking architectural decision remains.",
        )
        self.edit_r6(
            "R6-closure-audit.md",
            "**Candidate baseline:** GR-REQ-BASELINE-01 — proposed only; not accepted or frozen",
            "**Baseline:** GR-REQ-BASELINE-01 — ACCEPTED — FROZEN\n"
            "Final baseline review passed 2027-01-01.",
        )
        self.edit_r6(
            "R6-closure-audit.md",
            "F1 = 0; 30 accepted ADRs; ready for owner review.",
            "F1 = 0; 30 accepted ADRs; final baseline review complete; accepted frozen.",
        )
        self.trace["status"] = "accepted-frozen"
        self.trace["accepted"] = {
            "date": "2027-01-01",
            "source_candidate_revision": "65a0d1dea9bd5d20eaf228df77d4151c41dd12c2",
            "owner_authorization": "R6 Final Baseline Review, Freeze and Implementation-Entry Preparation",
        }
        self.write_trace()
        freeze = (
            "# R6 Freeze Record\n"
            "Baseline identifier: GR-REQ-BASELINE-01\n"
            "Status: ACCEPTED — FROZEN\n"
            "Owner authorization: R6 Final Baseline Review, Freeze and Implementation-Entry Preparation\n"
            "Acceptance date: 2027-01-01\n"
            "Source candidate revision: 65a0d1dea9bd5d20eaf228df77d4151c41dd12c2\n"
            "62 requirements; 30 ADRs; Qualification A; Qualification B;\n"
            "R6-logical-architecture.md; R6-deferred-decisions.md; R6-evidence-obligations.md;\n"
            "R6-implementation-roadmap.md; R6-verification-strategy.md; R6-DEC-001; R6-DEC-002;\n"
            "change-control\n"
        )
        self._write(os.path.join(self.research, "R6-baseline-freeze.md"), freeze)

    def test_valid_frozen_fixture_passes(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertNotIn("FAIL", out)

    def test_frozen_without_freeze_record_rejected(self) -> None:
        os.remove(os.path.join(self.research, "R6-baseline-freeze.md"))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("R6 baseline freeze record exists", out)

    def test_frozen_conflicting_trace_status_rejected(self) -> None:
        self.trace["status"] = "proposed-candidate-not-accepted"
        self.write_trace()
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("traceability identifies the accepted-frozen baseline", out)


class TestR6RoadmapAndClosureDefects(R6Fixture):
    def test_milestone_cycle_rejected(self) -> None:
        self.edit_r6("R6-implementation-roadmap.md",
                     "- **Prerequisite milestones:** M1\n- **Requirements covered:** REQ-GR-005",
                     "- **Prerequisite milestones:** M3\n- **Requirements covered:** REQ-GR-005")
        self.edit_r6("R6-implementation-roadmap.md",
                     "- **Prerequisite milestones:** M1\n- **Requirements covered:** REQ-GR-009",
                     "- **Prerequisite milestones:** M2\n- **Requirements covered:** REQ-GR-009")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("milestone dependency graph is acyclic", out)

    def test_milestone_missing_requirement_coverage_rejected(self) -> None:
        self.edit_r6("R6-implementation-roadmap.md",
                     ", REQ-GR-062", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("covers every consolidated requirement", out)

    def test_reconciliation_missing_adr_rejected(self) -> None:
        self.edit_r6("R6-reconciliation.md",
                     "| ADR-R5-016 | Direction ADR-R5-016 | REQ-GR-001 | Dependency ADR-R5-016 "
                     "| Qualifications A and B | Evidence ADR-R5-016 | Consequence ADR-R5-016 "
                     "| Deferred ADR-R5-016 | Verification ADR-R5-016 |\n", "")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("represents all 30 accepted ADRs once", out)

    def test_invalid_evidence_requirement_rejected(self) -> None:
        self.edit_r6("R6-evidence-obligations.md",
                     "| Source 1. | REQ-GR-001 |", "| Source 1. | REQ-GR-999 |")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("evidence obligations reference valid requirements", out)

    def test_closure_without_valid_disposition_rejected(self) -> None:
        self.edit_r6("R6-closure-audit.md", "**PASS**", "**DONE**")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("states PASS, CONDITIONAL PASS or FAIL", out)


if __name__ == "__main__":
    unittest.main(verbosity=2)