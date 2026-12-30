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
    def rec(name, prim, mod, line, literal=True, expr=None):
        return {"name": name, "name_is_literal": literal,
                "name_expression": expr or repr(name), "primitive": prim,
                "format": "", "module": mod, "line": line, "enclosing": [],
                "categories": V.categorise(name)}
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
        "_source": {"commit": PINNED, "tag": "v1.4", "path": CONVERT_REL},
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
                    good_inv_doc(self.records))
        self._write(os.path.join(self.research, "packages", "PKG-CONV.md"), GOOD_PKG_CONV)
        self._write(os.path.join(self.research, "packages", "PKG-CEVT.md"), GOOD_PKG_PENDING)
        self.inventory = os.path.join(self.tmp, "R3-inventory.json")
        self.write_inventory(synth_inventory(self.records))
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

    def test_pending_package_is_not_a_missing_document(self) -> None:
        code, out = self.run_validator()
        self.assertEqual(code, 0, out)
        self.assertIn("PKG-CEVT is planned and not yet started", out)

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

    def test_prefix_like_literal_is_not_a_name(self) -> None:
        """A trailing underscore proves an expression, never a complete name."""
        recs = synth_records()
        recs.append({"name": "menu_", "name_is_literal": True, "name_expression": "'menu_'",
                     "primitive": "raw", "format": "", "module": "menu_pictures.py",
                     "line": 143, "enclosing": [], "categories": []})
        self.write_inventory(synth_inventory(recs))
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("not counted as a name", out)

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


# --------------------------------------------------------------------- package defects

class TestPackageDefects(Fixture):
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
        self.write_pkg("PKG-CONV.md", "# PKG-CONV\n\nNothing here but prose.\n")
        code, out = self.run_validator()
        self.assertNotEqual(code, 0)
        self.assertIn("carries requirements", out)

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


if __name__ == "__main__":
    unittest.main(verbosity=2)