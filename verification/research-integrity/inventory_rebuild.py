#!/usr/bin/env python3
"""Rebuild the authoritative R3 format-inventory record from the reference corpus.

Provenance is ENFORCED, not observed: the corpus must be at the pinned commit and unmodified under
the inspected path, or this script refuses to produce a record. A failed run writes nothing, so a
previously good inventory is never replaced by an unvalidated one.

Call sites are found by AST, not by text matching. Argument expressions are classified rather than
assumed: a literal is a literal, and anything else is recorded as dynamic with its expression text.

Standard library only. Read-only against the corpus.
"""
from __future__ import annotations

import ast
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CONVERT_SUBPATH = os.path.join("native", "ct", "tools", "convert")

# ENFORCED. Not a preference: a mismatch aborts.
PINNED_COMMIT = "21d4d3d294a559fdac7b7f01661db0d1b462fdd7"
PINNED_REVISION_TAG = "v1.5"

PACK_PRIMITIVES = ("numbers", "records", "raw", "blocks")

# Keyword-derived memberships. These are a HEURISTIC for navigation, not a verified content
# taxonomy, and the record says so explicitly. Order must not affect any figure.
CATEGORIES: list[tuple[str, list[str]]] = [
    ("Visual art", ["tile", "sprite", "figure", "frame", "anim", "picture", "graphic",
                    "look", "font", "colour", "color", "palette", "image"]),
    ("Field & world", ["world", "place", "field", "map", "door", "warp", "town"]),
    ("Battle", ["battle", "attack", "enemy", "tech", "btlgfx", "action", "effect"]),
    ("Menu & UI", ["menu", "pause", "bag", "item", "shop", "armour", "weapon",
                   "accessory", "craft"]),
    ("Text & dialogue", ["message", "text", "dialog", "name", "title", "string",
                         "letter", "word", "script_common"]),
    ("Scene & cinematic", ["scene", "movie", "race", "end", "cinema", "cutscene"]),
    ("Characters & progression", ["character", "member", "stat", "level", "experience", "party"]),
    ("Audio", ["sound", "music", "song", "sample", "instrument"]),
    ("Shell & platform", ["shell", "touch", "control"]),
]


class ProvenanceError(Exception):
    pass


def corpus_root(explicit: str | None = None) -> str:
    return (explicit or os.environ.get("CT_CORPUS")
            or os.path.expanduser("~/Documents/GitHub/chronotrigger"))


def git(root: str, *args: str) -> str:
    env = dict(os.environ, GIT_OPTIONAL_LOCKS="0")
    r = subprocess.run(["git", "-C", root, *args], capture_output=True, text=True, env=env)
    if r.returncode != 0:
        raise ProvenanceError(f"git {' '.join(args)} failed: {r.stderr.strip()}")
    return r.stdout.strip()


def verify_provenance(root: str) -> dict:
    """Enforce the pin. Any doubt aborts."""
    convert = os.path.join(root, CONVERT_SUBPATH)
    if not os.path.isdir(convert):
        raise ProvenanceError(f"no conversion tool at {convert}")

    head = git(root, "rev-parse", "HEAD")
    if head != PINNED_COMMIT:
        raise ProvenanceError(
            f"corpus is at {head[:12]}, pinned to {PINNED_COMMIT[:12]}. "
            f"Refusing to build an inventory from a different revision.")

    # The pin names a commit; the working tree must still agree for the path under inspection.
    dirty = git(root, "status", "--porcelain", "--", CONVERT_SUBPATH)
    if dirty:
        raise ProvenanceError(
            "corpus working tree is modified under the inspected path:\n" + dirty)

    untracked = git(root, "ls-files", "--others", "--exclude-standard", "--", CONVERT_SUBPATH)
    if untracked:
        raise ProvenanceError(
            "untracked files present under the inspected path:\n" + untracked)

    # The release tag sits on the pinned ancestor (70c6290, v1.5);
    # HEAD may advance past it with changes outside the inspected
    # path.  Require the tag to be an ancestor of HEAD, not at HEAD.
    if not git(root, "tag", "--list", PINNED_REVISION_TAG):
        raise ProvenanceError(f"release tag {PINNED_REVISION_TAG} not present")
    tagged = git(root, "rev-parse", f"{PINNED_REVISION_TAG}^{{commit}}")
    if tagged not in git(root, "rev-list", head).splitlines():
        raise ProvenanceError(f"release tag {PINNED_REVISION_TAG} is not an ancestor of HEAD")

    return {"commit": head, "tag": PINNED_REVISION_TAG, "path": CONVERT_SUBPATH}


# --------------------------------------------------------------------------- AST extraction


def enclosing_kinds(tree: ast.AST) -> dict[tuple[int, int], list[str]]:
    """For each call line, the control structures enclosing it."""
    out: dict[tuple[int, int], list[str]] = {}

    def walk(node: ast.AST, stack: list[str]) -> None:
        for child in ast.iter_child_nodes(node):
            nxt = stack
            if isinstance(child, (ast.If, ast.IfExp, ast.While, ast.For, ast.AsyncFor,
                                  ast.Try, ast.With, ast.Assert)):
                nxt = stack + [type(child).__name__]
            if isinstance(child, ast.Call):
                out[(child.lineno, child.col_offset)] = list(nxt)
            walk(child, nxt)

    walk(tree, [])
    return out


def func_is_pack_call(node: ast.Call) -> bool:
    f = node.func
    return (isinstance(f, ast.Attribute)
            and f.attr in PACK_PRIMITIVES
            and isinstance(f.value, ast.Name) and f.value.id == "pack")


def classify_name(node: ast.expr | None) -> tuple[str, str | None, str]:
    """Classify a name argument by its SYNTACTIC STRUCTURE.

    Returns (kind, literal, structure). An AST string constant is a literal whatever it spells:
    a trailing underscore is not evidence of run-time assembly, and the previous implementation's
    heuristic there was simply wrong.

      missing     no argument was passed
      literal     a string constant
      dynamic     an expression that computes the name
      unresolved  a form this classifier does not recognise
    """
    if node is None:
        return "missing", None, "no argument"
    if isinstance(node, ast.Constant):
        if isinstance(node.value, str):
            return "literal", node.value, "str"
        return "unresolved", None, f"constant of type {type(node.value).__name__}"
    if isinstance(node, ast.JoinedStr):
        return "dynamic", None, "f-string"
    if isinstance(node, ast.BinOp):
        return "dynamic", None, f"binary {type(node.op).__name__}"
    if isinstance(node, ast.BinOp) or isinstance(node, ast.Mod):
        return "dynamic", None, "modulo format"
    if isinstance(node, ast.Call):
        return "dynamic", None, f"call {ast.unparse(node.func)[:24]}"
    if isinstance(node, (ast.IfExp, ast.BoolOp)):
        return "dynamic", None, type(node).__name__
    if isinstance(node, ast.Name):
        # A bare name is still not a literal: its value is not known from the source text here.
        return "dynamic", None, "name reference"
    return "unresolved", None, type(node).__name__


def extract(convert_dir: str, root: str) -> tuple[list[dict], list[dict]]:
    """Walk only the tracked Python inventory of the pinned path.

    Directory listing alone would also pick up ignored or stray files that no revision vouches
    for, which would silently widen the evidence base beyond what was verified.
    """
    records: list[dict] = []
    unresolved: list[dict] = []

    tracked = subprocess.run(
        ["git", "-C", root, "ls-files", "-z", "--", CONVERT_SUBPATH],
        capture_output=True, text=True, env=dict(os.environ, GIT_OPTIONAL_LOCKS="0"),
        check=True).stdout.split("\0")
    allowed = {os.path.basename(t) for t in tracked
               if t.endswith(".py") and os.path.dirname(t) == CONVERT_SUBPATH}

    on_disk = {f for f in os.listdir(convert_dir) if f.endswith(".py")}
    unexpected = sorted(on_disk - allowed)
    if unexpected:
        raise ProvenanceError(
            "untracked Python files present under the inspected path; refusing to widen the "
            "evidence base: " + ", ".join(unexpected))

    for fname in sorted(allowed):
        path = os.path.join(convert_dir, fname)
        with open(path, encoding="utf-8") as fh:
            source = fh.read()
        try:
            tree = ast.parse(source, filename=fname)
        except SyntaxError as exc:
            unresolved.append({"module": fname, "line": exc.lineno,
                               "reason": f"unparseable: {exc.msg}"})
            continue

        context = enclosing_kinds(tree)

        for node in ast.walk(tree):
            if not isinstance(node, ast.Call):
                continue
            # A pack.* call: record it.
            if func_is_pack_call(node):
                kind, lit, structure = classify_name(node.args[0] if node.args else None)
                fmt = None
                if len(node.args) > 1 and isinstance(node.args[1], ast.Constant):
                    fmt = node.args[1].value
                records.append({
                    "name": lit,
                    "name_kind": kind,
                    "name_structure": structure,
                    "primitive": node.func.attr,
                    "format": fmt or "",
                    "module": fname,
                    "line": node.lineno,
                    "enclosing": context.get((node.lineno, node.col_offset), []),
                })
                continue

            # Any OTHER call whose attribute names a packing primitive. Classify rather than
            # drop: the container's own methods delegate internally, and a same-named method on
            # an unrelated object is a genuine ambiguity that must stay visible.
            f = node.func
            if isinstance(f, ast.Attribute) and f.attr in PACK_PRIMITIVES:
                recv = ast.unparse(f.value) if isinstance(f.value, (ast.Name, ast.Attribute)) else "?"
                if fname == "pack.py" and recv == "self":
                    unresolved.append({
                        "module": fname, "line": node.lineno,
                        "receiver": recv,
                        "kind": "internal-delegation",
                        "reason": "a call inside the container module's own methods; not a "
                                  "section emission site",
                        "counted": False,
                    })
                else:
                    unresolved.append({
                        "module": fname, "line": node.lineno,
                        "receiver": recv,
                        "kind": "ambiguous-receiver",
                        "reason": f"packing-shaped call on receiver '{recv}', which is not the "
                                  f"container module. May be an unrelated same-named method.",
                        "counted": False,
                    })

    return records, unresolved


# --------------------------------------------------------------------------- aggregation


def categorise(name: str | None) -> list[str]:
    if not name:
        return []
    return [c for c, keys in CATEGORIES if any(k in name for k in keys)]


def build(records: list[dict], unresolved: list[dict], prov: dict) -> dict:
    for r in records:
        r["categories"] = categorise(r["name"])

    literals = [r for r in records if r["name_kind"] == "literal"]
    dynamic = [r for r in records if r["name_kind"] == "dynamic"]
    missing = [r for r in records if r["name_kind"] == "missing"]
    unresolved_args = [r for r in records if r["name_kind"] == "unresolved"]

    by_name: dict[str, list[int]] = {}
    for r in literals:
        by_name.setdefault(r["name"], []).append(r["line"])

    kinds: dict[str, int] = {}
    for r in records:
        kinds[r["name_kind"]] = kinds.get(r["name_kind"], 0) + 1
    structures: dict[str, int] = {}
    for r in records:
        structures[r["name_structure"]] = structures.get(r["name_structure"], 0) + 1

    hist: dict[int, int] = {}
    for r in records:
        n = len(r["categories"])
        hist[n] = hist.get(n, 0) + 1

    memberships = sum(len(r["categories"]) for r in records)
    classified = sum(1 for r in records if r["categories"])

    primitives: dict[str, int] = {}
    for r in records:
        primitives[r["primitive"]] = primitives.get(r["primitive"], 0) + 1

    cat_table = {}
    for cat, _ in CATEGORIES:
        members = [r for r in records if cat in r["categories"]]
        if not members:
            continue
        prim: dict[str, int] = {}
        for r in members:
            prim[r["primitive"]] = prim.get(r["primitive"], 0) + 1
        cat_table[cat] = {"memberships": len(members), "primitives": prim}

    conditional = [r for r in records if r["enclosing"]]

    return {
        "_generated_by": "inventory_rebuild.py",
        "_method": "Python AST analysis; not text matching",
        "_coverage": ("Syntactic coverage of packing-shaped invocation patterns in the tracked "
                      "Python inventory of the pinned path. Not a proof of run-time emission and "
                      "not exhaustive invocation resolution: a call reached through an alias or a "
                      "dynamically resolved attribute would not appear as a pack.* call."),
        "_source": prov,
        "_category_basis": ("KEYWORD-DERIVED HEURISTIC. Categories are a navigation aid, not a "
                            "verified content taxonomy. Memberships overlap by construction and "
                            "must not be read as a semantic classification of content."),
        "_runtime_note": ("No figure below is a bound on sections emitted at run time. Emission "
                          "depends on execution conditions not established here, and conditional "
                          "call sites may not execute at all."),
        "_dynamic_vs_conditional": ("Name dynamism and conditional execution are INDEPENDENT "
                                    "properties. A dynamic name says how the label is computed; a "
                                    "conditional site says whether the call runs. They may "
                                    "coincide in count while describing different call sites."),
        "counts": {
            "call_sites": len(records),
            "name_kinds": kinds,
            "name_structures": structures,
            "literal_named_call_sites": len(literals),
            "dynamic_named_call_sites": len(dynamic),
            "missing_name_arguments": len(missing),
            "unresolved_name_arguments": len(unresolved_args),
            "distinct_literal_names": len(by_name),
            "repeated_literal_names": sorted(n for n, v in by_name.items() if len(v) > 1),
            "conditionally_executed": len(conditional),
            "unresolved_patterns": len(unresolved),
        },
        "primitives": primitives,
        "categories": cat_table,
        "membership": {
            "total_memberships": memberships,
            "classified_records": classified,
            "unclassified_records": len(records) - classified,
            "additional_memberships": memberships - classified,
            "multi_category_records": sum(v for k, v in hist.items() if k > 1),
            "by_match_count": {str(k): v for k, v in sorted(hist.items())},
        },
        "record_formats": sorted({r["format"] for r in records if r["format"]}),
        # OD-R0-04: source references and described STRUCTURE only. Reproducing the upstream
        # expression text would copy reconstructed source for no research gain.
        "dynamic_expressions": [{"module": r["module"], "line": r["line"],
                                 "structure": r["name_structure"]} for r in dynamic],
        "unresolved": unresolved,
        "records": records,
    }


SUPERSESSION = [
    {
        "figure": "distinct literal section names = 392",
        "superseded_by": "distinct_literal_names, recomputed by AST",
        "cause": "The regex parse accepted any identifier-shaped literal. AST analysis separates "
                 "true literals from expressions and reports prefix-like forms separately.",
    },
    {
        "figure": "actual emitted sections >= 392 (a lower bound)",
        "superseded_by": "no emitted-section figure",
        "cause": "A static call-site count is not a bound on run-time emission. Conditional call "
                 "sites may never execute; the bound was asserted without evidence for it.",
    },
]


def main(argv: list[str]) -> int:
    out = argv[1] if len(argv) > 1 else os.path.join(HERE, "R3-inventory.json")
    root = corpus_root(argv[2] if len(argv) > 2 else None)

    try:
        prov = verify_provenance(root)
    except ProvenanceError as exc:
        print(f"PROVENANCE FAILURE — no inventory written:\n  {exc}", file=sys.stderr)
        return 3

    convert = os.path.join(root, CONVERT_SUBPATH)
    records, unresolved = extract(convert, root)
    record = build(records, unresolved, prov)
    record["_supersessions"] = SUPERSESSION

    tmp = out + ".tmp"
    with open(tmp, "w", encoding="utf-8") as fh:
        json.dump(record, fh, indent=2)
        fh.write("\n")
    os.replace(tmp, out)

    c, m = record["counts"], record["membership"]
    print(f"provenance verified: {prov['commit'][:12]} ({prov['tag']}), tree clean")
    print(f"wrote {out}")
    print(f"  call sites              {c['call_sites']}")
    print(f"  literal-named           {c['literal_named_call_sites']}")
    print(f"  dynamic-named           {c['dynamic_named_call_sites']}")
    print(f"  name kinds              {c['name_kinds']}")
    print(f"  distinct literal names  {c['distinct_literal_names']}")
    print(f"  unresolved arguments    {c['unresolved_name_arguments']}")
    print(f"  conditionally executed  {c['conditionally_executed']}")
    print(f"  unresolved patterns     {c['unresolved_patterns']}")
    print(f"  memberships {m['total_memberships']} / classified {m['classified_records']}"
          f" -> additional {m['additional_memberships']}")
    for u in unresolved[:5]:
        print(f"  UNRESOLVED {u['module']}:{u['line']} — {u['reason']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))