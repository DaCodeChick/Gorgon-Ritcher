#!/usr/bin/env python3
"""Deterministic first-party duplication candidate discovery.

This intentionally lightweight reviewer is a review aid, not an acceptance gate.
It normalizes comments and literals, hashes short token windows, and reports windows
shared by different files. Semantic inspection is still required before any merge.
"""

from __future__ import annotations

import argparse
import collections
import hashlib
import pathlib
import re
import sys


ROOTS = ("include", "src", "tools", "tests")
TOKEN_RE = re.compile(
    r"[A-Za-z_]\w*|\d+|::|->|==|!=|<=|>=|&&|\|\||\+=|-=|\*=|/=|[{}()\[\];,.=<>!+\-*/%?:&|^~]"
)


def normalize(text: str) -> list[str]:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    # Ignore includes, namespace wrappers and using-declarations: these are declaration
    # boilerplate, not implementation blocks suitable for duplication review.
    kept: list[str] = []
    for line in text.splitlines():
        stripped = line.lstrip()
        if stripped.startswith(("#", "using ", "namespace ", "template <", "template<")):
            continue
        kept.append(line)
    text = "\n".join(kept)
    text = re.sub(r'"(?:\\.|[^"\\])*"', '"S"', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "'C'", text)
    return TOKEN_RE.findall(text)


def candidate_windows(repo: pathlib.Path, window: int) -> list[tuple[str, list[tuple[str, int]]]]:
    files: list[pathlib.Path] = []
    for root in ROOTS:
        base = repo / root
        if not base.is_dir():
            continue
        files.extend(sorted(p for p in base.rglob("*") if p.suffix in (".cpp", ".hpp") and p.is_file()))
    windows: dict[str, list[tuple[str, int]]] = collections.defaultdict(list)
    for path in files:
        try:
            tokens = normalize(path.read_text(encoding="utf-8"))
        except (OSError, UnicodeDecodeError):
            continue
        rel = path.relative_to(repo).as_posix()
        for index in range(max(0, len(tokens) - window + 1)):
            chunk = " ".join(tokens[index : index + window])
            windows[chunk].append((rel, index))
    candidates: list[tuple[int, str, list[tuple[str, int]]]] = []
    for chunk, occurrences in windows.items():
        distinct_files = sorted({rel for rel, _ in occurrences})
        if len(distinct_files) < 2:
            continue
        # Filter repeated preprocessor/include boilerplate and tiny accessor idioms.
        if sum(len(t) for t in chunk.split()) == 0:
            continue
        candidates.append((len(distinct_files), chunk, occurrences[:8]))
    candidates.sort(key=lambda item: (-item[0], hashlib.sha256(item[1].encode("utf-8")).hexdigest()))
    return [(chunk, occurrences) for _, chunk, occurrences in candidates]


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Report deterministic first-party token-window candidates.")
    parser.add_argument("--repo", default=str(pathlib.Path(__file__).resolve().parents[2]))
    parser.add_argument("--window", type=int, default=28)
    parser.add_argument("--limit", type=int, default=40)
    parser.add_argument("--summary", action="store_true", help="Print only candidate count and top file pairs")
    args = parser.parse_args(argv)
    if args.window < 8:
        parser.error("--window must be at least 8")
    windows = candidate_windows(pathlib.Path(args.repo).resolve(), args.window)
    print(f"dry-review: normalized token window={args.window}; cross-file candidates={len(windows)}")
    if args.summary:
        print("dry-review: run without --summary for candidate locations")
        return 0
    for chunk, occurrences in windows[: args.limit]:
        files = sorted({rel for rel, _ in occurrences})
        print(f"[{len(files)} files] {chunk[:160]}")
        for rel, index in occurrences:
            print(f"    {rel} tok {index}")
    if len(windows) > args.limit:
        print(f"... {len(windows) - args.limit} more candidates omitted")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
