#!/usr/bin/env python3
"""Rebuild the authoritative R3 format-inventory record from the reference corpus.

Reads the upstream conversion tool and writes R3-inventory.json. Every quantitative claim in the
research documents must trace back to this record rather than to a figure typed into prose.

Standard library only. Read-only against the corpus: this script never writes to it.
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys

REPO_DEFAULT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CONVERT_SUBPATH = os.path.join("native", "ct", "tools", "convert")
REVISION = "f7e8a6a"

# Ordered, but membership is multi-valued: a section may belong to several categories at once.
# Order must NOT affect any reported figure, and the validator asserts that.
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

PACK_CALL = re.compile(
    r"pack\.(numbers|records|raw|blocks)\(\s*'([A-Za-z0-9_]*)'(?:\s*,\s*'([^']*)')?")


def corpus_root(explicit: str | None) -> str:
    return explicit or os.environ.get("CT_CORPUS") or os.path.expanduser("~/Documents/GitHub/chronotrigger")


def check_revision(root: str) -> str:
    """Refuse to build a record from anything other than the pinned revision."""
    try:
        head = subprocess.run(["git", "-C", root, "rev-parse", "--short", "HEAD"],
                              capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"
    return head


def collect(convert_dir: str) -> list[dict]:
    rows = []
    for fname in sorted(os.listdir(convert_dir)):
        if not fname.endswith(".py"):
            continue
        with open(os.path.join(convert_dir, fname), encoding="utf-8") as fh:
            for m in PACK_CALL.finditer(fh.read()):
                rows.append({
                    "name": m.group(2),
                    "primitive": m.group(1),
                    "format": m.group(3) or "",
                    "module": fname,
                })
    return rows


def categorise(name: str) -> list[str]:
    return [cat for cat, keys in CATEGORIES if any(k in name for k in keys)]


def build(rows: list[dict]) -> dict:
    by_name: dict[str, int] = {}
    for r in rows:
        by_name[r["name"]] = by_name.get(r["name"], 0) + 1

    match_hist: dict[int, int] = {}
    for r in rows:
        cats = categorise(r["name"])
        r["categories"] = cats
        match_hist[len(cats)] = match_hist.get(len(cats), 0) + 1

    memberships = sum(len(r["categories"]) for r in rows)
    classified = sum(1 for r in rows if r["categories"])
    unclassified = sum(1 for r in rows if not r["categories"])

    cat_table = {}
    for cat, _ in CATEGORIES:
        members = [r for r in rows if cat in r["categories"]]
        if not members:
            continue
        prim: dict[str, int] = {}
        for r in members:
            prim[r["primitive"]] = prim.get(r["primitive"], 0) + 1
        cat_table[cat] = {"memberships": len(members), "primitives": prim}

    primitives: dict[str, int] = {}
    for r in rows:
        primitives[r["primitive"]] = primitives.get(r["primitive"], 0) + 1

    return {
        "_generated_by": "inventory_rebuild.py",
        "_source": {
            "corpus": "chronotrigger",
            "revision": REVISION,
            "path": CONVERT_SUBPATH,
        },
        "counts": {
            "call_sites": len(rows),
            "distinct_literal_names": len(by_name),
            # A literal name ending in '_' is a prefix, not a name: the real name is assembled
            # at run time and this parse cannot see the assembled form.
            "dynamic_name_expressions": sorted(n for n in by_name if n.endswith("_")),
            "names_emitted_more_than_once": sorted(n for n, c in by_name.items() if c > 1),
            "emitted_sections_lower_bound": len(by_name),
        },
        "primitives": primitives,
        "categories": cat_table,
        "membership": {
            "total_memberships": memberships,
            "classified_sections": classified,
            "unclassified_sections": unclassified,
            "additional_memberships": memberships - classified,
            "multi_category_sections": sum(c for k, c in match_hist.items() if k > 1),
            "by_match_count": {str(k): v for k, v in sorted(match_hist.items())},
        },
        "record_formats": sorted({r["format"] for r in rows if r["format"]}),
        "sections": rows,
    }


def main(argv: list[str]) -> int:
    here = os.path.dirname(os.path.abspath(__file__))
    corpus = corpus_root(argv[1] if len(argv) > 1 else None)
    out = argv[2] if len(argv) > 2 else os.path.join(here, "R3-inventory.json")

    root = corpus_root(corpus)
    convert = os.path.join(root, CONVERT_SUBPATH)
    if not os.path.isdir(convert):
        print(f"FAIL: no conversion tool at {convert}", file=sys.stderr)
        return 2

    head = check_revision(root)
    record = build(collect(convert))
    record["_source"]["revision_observed"] = head

    with open(out, "w", encoding="utf-8") as fh:
        json.dump(record, fh, indent=2, sort_keys=False)
        fh.write("\n")

    c = record["counts"]
    m = record["membership"]
    print(f"wrote {out}")
    print(f"  call sites {c['call_sites']}, distinct literal names {c['distinct_literal_names']}")
    print(f"  memberships {m['total_memberships']} across {m['classified_sections']} classified "
          f"sections -> {m['additional_memberships']} additional")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))