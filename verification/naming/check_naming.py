#!/usr/bin/env python3
"""Deterministic first-party C++ identifier naming verifier.

This is a declaration-aware structural checker, not a full C++ parser. It
tokenizes first-party C++ sources while ignoring comments, string/character
literals and raw strings, then checks declarations and declarators against
the project naming conventions. The compiler-aware clang-tidy configuration
in .clang-tidy is an optional complementary check; this script has no
third-party Python or clang-tidy dependencies and never modifies sources.
"""

from __future__ import annotations

import argparse
import fnmatch
import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

CPP_EXTENSIONS = {".hpp", ".h", ".cpp", ".cc", ".cxx"}
SCOPE_DIRS = ("include", "src", "tools", "tests")

# Documented, extensible project acronym vocabulary. Additions require a
# documentation update in docs/engineering/cpp-naming-conventions.md.
ACRONYMS = (
    "CT",
    "ID",
    "RNG",
    "VM",
    "NPC",
    "ROM",
    "UTF8",
    "SDL",
    "API",
    "ECS",
    "SHA256",
    "CRC32",
    "RGBA",
    "UI",
    "IO",
    "HP",
    "MP",
    "ATB",
)
PROPER_NAMES = ("Luau", "EnTT", "FNV1a64", "FNV1a")
ACRONYM_RE = re.compile(
    "|".join(sorted([re.escape(a) for a in ACRONYMS], key=len, reverse=True))
)
LOWER_ACRONYMS = tuple(sorted({a.lower() for a in ACRONYMS}, key=len, reverse=True))

PASCAL_RE = re.compile(r"^[A-Z][A-Za-z0-9]*$")
LOWER_CAMEL_RE = re.compile(r"^[a-z][A-Za-z0-9]*$")
UPPER_SNAKE_RE = re.compile(r"^[A-Z][A-Z0-9]*(?:_[A-Z0-9]+)*$")
SNAKE_FILE_RE = re.compile(r"^[a-z][a-z0-9]*(?:_[a-z0-9]+)*$")

KEYWORDS = {
    "alignas",
    "alignof",
    "asm",
    "auto",
    "bitand",
    "bitor",
    "bool",
    "break",
    "case",
    "catch",
    "char",
    "char8_t",
    "char16_t",
    "char32_t",
    "class",
    "compl",
    "concept",
    "const",
    "consteval",
    "constexpr",
    "constinit",
    "const_cast",
    "continue",
    "co_await",
    "co_return",
    "co_yield",
    "decltype",
    "default",
    "delete",
    "do",
    "double",
    "dynamic_cast",
    "else",
    "enum",
    "explicit",
    "export",
    "extern",
    "false",
    "final",
    "float",
    "for",
    "friend",
    "goto",
    "if",
    "inline",
    "int",
    "long",
    "mutable",
    "namespace",
    "new",
    "noexcept",
    "not",
    "not_eq",
    "nullptr",
    "operator",
    "or",
    "or_eq",
    "override",
    "private",
    "protected",
    "public",
    "register",
    "reinterpret_cast",
    "requires",
    "restrict",
    "return",
    "short",
    "signed",
    "sizeof",
    "static",
    "static_assert",
    "static_cast",
    "struct",
    "switch",
    "template",
    "this",
    "thread_local",
    "throw",
    "true",
    "try",
    "typedef",
    "typeid",
    "typename",
    "union",
    "unsigned",
    "using",
    "virtual",
    "void",
    "volatile",
    "wchar_t",
    "while",
    "xor",
    "xor_eq",
}
SPECIFIER_KEYWORDS = {
    "alignas",
    "const",
    "consteval",
    "constexpr",
    "constinit",
    "explicit",
    "extern",
    "friend",
    "inline",
    "mutable",
    "register",
    "static",
    "thread_local",
    "virtual",
    "volatile",
}
BUILTIN_TYPE_KEYWORDS = {
    "auto",
    "bool",
    "char",
    "char8_t",
    "char16_t",
    "char32_t",
    "double",
    "float",
    "int",
    "long",
    "short",
    "signed",
    "unsigned",
    "void",
    "wchar_t",
}
CONTROL_WITH_DECL = {"for", "if", "while", "switch", "catch"}
EXTERNAL_PREFIXES = ("lua_", "luaL_", "SDL_", "entt_", "Luau", "LUA_")
EXTERNAL_NAMESPACES = {"std", "entt", "Luau", "lua"}
DETAIL_NAMESPACE_NAMES = {"detail", "Detail"}
MULTI_CHAR = (
    "...",
    "->*",
    "::",
    "->",
    "&&",
    "||",
    "==",
    "!=",
    "<=",
    ">=",
    "++",
    "--",
    "+=",
    "-=",
    "*=",
    "/=",
    "%=",
    "&=",
    "|=",
    "^=",
)


@dataclass
class Token:
    value: str
    line: int
    col: int
    kind: str  # ident | number | punct


@dataclass
class Finding:
    path: str
    line: int
    col: int
    identifier: str
    rule: str
    message: str

    def sort_key(self):
        return (self.path, self.line, self.col, self.rule, self.identifier)

    def format(self):
        return (
            f"{self.path}:{self.line}:{self.col}: error: [{self.rule}] "
            f"'{self.identifier}': {self.message}"
        )


@dataclass
class MacroDef:
    name: str
    line: int
    col: int
    params: list[str]


def _update_position(text: str, start: int, end: int, line: int, col: int):
    chunk = text[start:end]
    newlines = chunk.count("\n")
    if newlines:
        line += newlines
        col = len(chunk) - chunk.rfind("\n")
    else:
        col += len(chunk)
    return line, col


def tokenize(text: str):
    """Returns (tokens, macro_definitions). Comments/literals are skipped."""
    tokens: list[Token] = []
    macros: list[MacroDef] = []
    i = 0
    n = len(text)
    line = 1
    col = 1
    at_line_start = True
    while i < n:
        c = text[i]
        if c == "\n":
            line += 1
            col = 1
            i += 1
            at_line_start = True
            continue
        if c in " \t\r\f\v":
            col += 1
            i += 1
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            j = n if j < 0 else j
            col += j - i
            i = j
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            line, col = _update_position(text, i, j, line, col)
            i = j
            continue
        if c == "#" and at_line_start:
            # Preprocessor directive, including continuation lines.
            j = i
            while j < n:
                k = text.find("\n", j)
                k = n if k < 0 else k
                if k > 0 and text[k - 1] == "\\":
                    j = k + 1
                    continue
                j = k
                break
            directive = text[i:j]
            m = re.match(r"#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)", directive)
            if m:
                name = m.group(1)
                params: list[str] = []
                rest = directive[m.end() :]
                if rest.startswith("("):
                    close = rest.find(")")
                    if close > 0:
                        params = [
                            p.strip()
                            for p in rest[1:close].split(",")
                            if p.strip()
                        ]
                name_line = line
                name_col = col + m.start(1)
                macros.append(MacroDef(name, name_line, name_col, params))
            line, col = _update_position(text, i, j, line, col)
            i = j
            at_line_start = False
            continue
        at_line_start = False
        # Raw string literals.
        if c == "R" and i + 1 < n and text[i + 1] == '"':
            m = re.match(r'R"([^(\s]*)\(', text[i:])
            if m:
                delim = m.group(1)
                terminator = ")" + delim + '"'
                end = text.find(terminator, i + m.end())
                j = n if end < 0 else end + len(terminator)
                line, col = _update_position(text, i, j, line, col)
                i = j
                continue
        if c in ('"', "'"):
            quote = c
            j = i + 1
            while j < n:
                if text[j] == "\\":
                    j += 2
                    continue
                if text[j] == quote:
                    j += 1
                    break
                j += 1
            line, col = _update_position(text, i, j, line, col)
            i = j
            continue
        if c.isalpha() or c == "_":
            j = i + 1
            while j < n and (text[j].isalnum() or text[j] == "_"):
                j += 1
            tokens.append(Token(text[i:j], line, col, "ident"))
            col += j - i
            i = j
            continue
        if c.isdigit():
            j = i + 1
            while j < n and (text[j].isalnum() or text[j] in "._'"):
                j += 1
            tokens.append(Token(text[i:j], line, col, "number"))
            col += j - i
            i = j
            continue
        matched = None
        for op in MULTI_CHAR:
            if text.startswith(op, i):
                matched = op
                break
        if matched:
            tokens.append(Token(matched, line, col, "punct"))
            col += len(matched)
            i += len(matched)
        else:
            tokens.append(Token(c, line, col, "punct"))
            col += 1
            i += 1
    return tokens, macros


def build_pairs(tokens: list[Token]):
    pairs: dict[int, int] = {}
    stacks = {"(": [], "[": [], "{": []}
    closing = {")": "(", "]": "[", "}": "{"}
    for i, tok in enumerate(tokens):
        v = tok.value
        if v in stacks:
            stacks[v].append(i)
        elif v in closing:
            st = stacks[closing[v]]
            if st:
                o = st.pop()
                pairs[o] = i
                pairs[i] = o
    return pairs


def split_top_level(tokens: list[Token], start: int, end: int, pairs, sep: str):
    """Split token index range on sep at nested () [] {} <> depth zero."""
    parts = []
    part_start = start
    paren = bracket = brace = angle = 0
    i = start
    while i < end:
        v = tokens[i].value
        if v == "(":
            if paren == 0 and bracket == 0 and brace == 0 and angle == 0:
                pass
            if i in pairs:
                close = pairs[i]
                if close < end:
                    i = close + 1
                    continue
            paren += 1
        elif v == ")":
            paren = max(0, paren - 1)
        elif v == "[":
            bracket += 1
        elif v == "]":
            bracket = max(0, bracket - 1)
        elif v == "{":
            brace += 1
        elif v == "}":
            brace = max(0, brace - 1)
        elif v == "<":
            angle += 1
        elif v == ">":
            angle = max(0, angle - 1)
        elif v == sep and paren == 0 and bracket == 0 and brace == 0 and angle == 0:
            parts.append((part_start, i))
            part_start = i + 1
        i += 1
    parts.append((part_start, end))
    return parts


def find_matching_angle(tokens: list[Token], start: int, end: int):
    """Given tokens[start] == '<', returns index of matching '>' or None."""
    depth = 0
    paren = bracket = brace = 0
    i = start
    while i < end:
        v = tokens[i].value
        if v == "(":
            paren += 1
        elif v == ")":
            paren = max(0, paren - 1)
        elif v == "[":
            bracket += 1
        elif v == "]":
            bracket = max(0, bracket - 1)
        elif v == "{":
            brace += 1
        elif v == "}":
            brace = max(0, brace - 1)
        elif paren == 0 and bracket == 0 and brace == 0:
            if v == "<":
                depth += 1
            elif v == ">":
                depth -= 1
                if depth == 0:
                    return i
        i += 1
    return None


def _is_identifier(tok: Token):
    return tok.kind == "ident"


def check_acronyms(name: str, style: str):
    """Returns an acronym-rule message or None. style: pascal | lower | upper."""
    if style == "upper":
        return None
    base = name
    if style == "lower":
        # Strip a legal trailing private/protected member underscore first.
        base = name[:-1] if name.endswith("_") and not name.endswith("__") else name
    if not base:
        return None
    # Remove official proper names before acronym segmentation so that names
    # such as `LuauVM`, `EnTTRegistry` and `FNV1a64Hasher` are checked only on
    # their remaining components.
    for proper in PROPER_NAMES:
        base = base.replace(proper, "")
    if not base:
        return None
    if style == "lower":
        lowered = base.lower()
        for acr in sorted(ACRONYMS, key=len, reverse=True):
            low = acr.lower()
            # A leading acronym in lowerCamelCase must be entirely lowercase.
            if lowered.startswith(low):
                rest = base[len(acr) :]
                if rest == "" or rest[0].isupper() or rest[0].isdigit():
                    if base[: len(acr)] != low:
                        return (
                            f"leading acronym '{acr}' must be lowercase "
                            f"'{low}' in lowerCamelCase ('{low}{rest}')"
                        )
                    break
            # Partially lowercased leading acronym, for example `rOMPath`,
            # `vMState`, `rNGSeed` or `nPCDefinition`.
            partial = acr[0].lower() + acr[1:]
            if len(acr) > 1 and base.startswith(partial):
                rest = base[len(acr) :]
                if rest == "" or rest[0].isupper() or rest[0].isdigit():
                    return (
                        f"leading acronym '{acr}' must be entirely lowercase "
                        f"'{low}' in lowerCamelCase ('{low}{rest}')"
                    )
    parts = _identifier_parts(base)
    for part in parts:
        if part.isdigit():
            continue
        for acr in ACRONYMS:
            if part.lower() == acr.lower() and part != acr:
                if style == "lower" and part == acr.lower():
                    # Full lowercase acronym is legal only as the leading
                    # component of a lowerCamelCase identifier.
                    if base.startswith(part) and (
                        len(base) == len(part) or not base[len(part)].islower()
                    ):
                        continue
                return (
                    f"acronym '{acr}' must keep uppercase spelling "
                    f"'{acr}' in this identifier"
                )
    return None


def _identifier_parts(base: str):
    """Split an identifier into case/acronym-aware parts for validation."""
    parts = []
    for chunk in base.split("_"):
        i = 0
        n = len(chunk)
        while i < n:
            c = chunk[i]
            if c.isupper():
                if i + 1 < n and chunk[i + 1].islower():
                    j = i + 1
                    while j < n and (chunk[j].islower() or chunk[j].isdigit()):
                        j += 1
                    parts.append(chunk[i:j])
                    i = j
                    continue
                j = i + 1
                while j < n and chunk[j].isupper():
                    j += 1
                if j < n and chunk[j].islower() and j - i > 1:
                    # Last uppercase starts the following Pascal word.
                    parts.append(chunk[i : j - 1])
                    i = j - 1
                    continue
                while j < n and chunk[j].isdigit():
                    j += 1
                parts.append(chunk[i:j])
                i = j
                continue
            if c.islower():
                j = i + 1
                while j < n and chunk[j].islower():
                    j += 1
                while j < n and chunk[j].isdigit():
                    j += 1
                parts.append(chunk[i:j])
                i = j
                continue
            j = i + 1
            while j < n and chunk[j].isdigit():
                j += 1
            parts.append(chunk[i:j])
            i = j
    return parts

def check_name(
    path: str,
    tok: Token,
    category: str,
    expected: str,
    findings: list[Finding],
    exceptions: list[dict],
    trailing_underscore_rule: str | None = None,
):
    name = tok.value
    if is_exception(path, name, category, expected, exceptions):
        return
    if name.startswith("__") or name in ("main",):
        return
    if expected == "pascal":
        if not PASCAL_RE.match(name):
            findings.append(
                Finding(
                    path,
                    tok.line,
                    tok.col,
                    name,
                    f"{category}-case",
                    f"{category} must use PascalCase",
                )
            )
        else:
            msg = check_acronyms(name, "pascal")
            if msg:
                findings.append(Finding(path, tok.line, tok.col, name, "acronym-case", msg))
        return
    if expected == "lower":
        if trailing_underscore_rule is not None:
            base = name[:-1] if name.endswith("_") else name
            if name.endswith("__"):
                findings.append(
                    Finding(
                        path,
                        tok.line,
                        tok.col,
                        name,
                        "member-suffix",
                        "use exactly one trailing underscore for private/protected data members",
                    )
                )
            elif trailing_underscore_rule == "require" and not name.endswith("_"):
                findings.append(
                    Finding(
                        path,
                        tok.line,
                        tok.col,
                        name,
                        "private-member-suffix"
                        if category == "private-member"
                        else "protected-member-suffix",
                        "private/protected data members require a single trailing underscore",
                    )
                )
            if trailing_underscore_rule == "forbid" and name.endswith("_"):
                findings.append(
                    Finding(
                        path,
                        tok.line,
                        tok.col,
                        name,
                        "public-member-suffix",
                        "public data members must not use a trailing underscore",
                    )
                )
            if not LOWER_CAMEL_RE.match(base):
                findings.append(
                    Finding(
                        path,
                        tok.line,
                        tok.col,
                        name,
                        f"{category}-case",
                        f"{category} must use lowerCamelCase",
                    )
                )
            else:
                msg = check_acronyms(base, "lower")
                if msg:
                    findings.append(Finding(path, tok.line, tok.col, name, "acronym-case", msg))
            return
        if not LOWER_CAMEL_RE.match(name):
            findings.append(
                Finding(
                    path,
                    tok.line,
                    tok.col,
                    name,
                    f"{category}-case",
                    f"{category} must use lowerCamelCase",
                )
            )
        else:
            msg = check_acronyms(name, "lower")
            if msg:
                findings.append(Finding(path, tok.line, tok.col, name, "acronym-case", msg))
        return
    if expected == "upper":
        if not UPPER_SNAKE_RE.match(name):
            findings.append(
                Finding(
                    path,
                    tok.line,
                    tok.col,
                    name,
                    f"{category}-case",
                    f"{category} must use UPPER_SNAKE_CASE",
                )
            )


def is_exception(path: str, identifier: str, category: str, rule: str | None, exceptions: list[dict]):
    for exc in exceptions:
        ep = exc.get("path", "*")
        if not fnmatch.fnmatch(path, ep):
            continue
        if exc.get("identifier") not in (None, "*", identifier):
            continue
        er = exc.get("rule")
        if er not in (None, "*"):
            allowed = {
                category,
                f"{category}-case",
                f"{category}-suffix",
                "acronym-case",
            }
            if rule is not None:
                allowed.add(rule)
            if er not in allowed and not str(er) == "*":
                continue
        return True
    return False


def _line_col(text: str, offset: int) -> tuple[int, int]:
    line = text.count("\n", 0, offset) + 1
    last_newline = text.rfind("\n", 0, offset)
    col = offset + 1 if last_newline < 0 else offset - last_newline
    return line, col


def _strip_cmake_comments(text: str) -> str:
    """Replace CMake comments with spaces while preserving offsets and strings."""
    chars = list(text)
    i = 0
    n = len(chars)
    in_quote = False
    while i < n:
        c = chars[i]
        if in_quote:
            if c == "\\" and i + 1 < n:
                i += 2
                continue
            if c == "\"":
                in_quote = False
            i += 1
            continue
        if c == "\"":
            in_quote = True
            i += 1
            continue
        if c == "#":
            if i + 1 < n and chars[i + 1] == "[":
                close = text.find("]]", i + 2)
                end = n if close < 0 else close + 2
            else:
                end = text.find("\n", i)
                end = n if end < 0 else end
            for k in range(i, end):
                if chars[k] != "\n":
                    chars[k] = " "
            i = end
            continue
        i += 1
    return "".join(chars)


class Verifier:
    def __init__(self, root: Path, exceptions: list[dict] | None = None):
        self.root = root
        self.exceptions = exceptions or []
        self.findings: list[Finding] = []
        self.known_types: set[str] = set()
        self.macros: list[tuple[str, MacroDef]] = []
        self.cpp_namespaces: set[str] = set()
        self.cmake_aliases: set[str] = set()

    # ------------------------------------------------------------------
    # Entry point
    # ------------------------------------------------------------------
    def run(self):
        files: list[Path] = []
        for scope in SCOPE_DIRS:
            base = self.root / scope
            if not base.is_dir():
                continue
            for p in sorted(base.rglob("*")):
                if p.is_file() and p.suffix in CPP_EXTENSIONS:
                    files.append(p)
        # Check directory and file names in scope.
        checked_dirs = set()
        for p in files:
            rel = p.relative_to(self.root)
            for parent in [rel.parent, *rel.parent.parents]:
                if str(parent) == ".":
                    continue
                if parent.parts[0] not in SCOPE_DIRS:
                    continue
                if parent not in checked_dirs:
                    checked_dirs.add(parent)
                    for part in parent.parts[1:]:
                        if not SNAKE_FILE_RE.match(part):
                            self.findings.append(
                                Finding(
                                    str(parent),
                                    1,
                                    1,
                                    part,
                                    "directory-case",
                                    "directory names must use snake_case",
                                )
                            )
            if not SNAKE_FILE_RE.match(p.stem):
                self.findings.append(
                    Finding(
                        str(rel),
                        1,
                        1,
                        p.stem,
                        "filename-case",
                        "C++ header/source filenames must use snake_case",
                    )
                )
        parsed = []
        for p in files:
            rel = str(p.relative_to(self.root))
            text = p.read_text(encoding="utf-8")
            tokens, macros = tokenize(text)
            self.macros.extend((rel, m) for m in macros)
            parsed.append((rel, tokens))
        for rel, tokens in parsed:
            self._collect_known_types(tokens)
        for rel, tokens in parsed:
            self._check_macros(rel)
            self._check_detail_references(rel, tokens)
            pairs = build_pairs(tokens)
            self._scan_container(rel, tokens, 0, len(tokens), pairs, kind="file", class_name=None, access="public")
        self._check_cmake_targets()
        self.findings.sort(key=Finding.sort_key)
        return self.findings

    def _rule_excepted(self, path: str, identifier: str, rule: str) -> bool:
        for exc in self.exceptions:
            ep = exc.get("path", "*")
            if not fnmatch.fnmatch(path, ep):
                continue
            if exc.get("identifier") not in (None, "*", identifier):
                continue
            er = exc.get("rule")
            if er in (None, "*", rule):
                return True
        return False

    def _add_rule_finding(self, path: str, line: int, col: int, identifier: str, rule: str, message: str):
        if not self._rule_excepted(path, identifier, rule):
            self.findings.append(Finding(path, line, col, identifier, rule, message))

    # ------------------------------------------------------------------
    # Eliminated first-party detail namespace references
    # ------------------------------------------------------------------
    def _check_detail_references(self, rel: str, tokens: list[Token]):
        n = len(tokens)
        for i, tok in enumerate(tokens):
            if tok.kind != "ident" or tok.value not in DETAIL_NAMESPACE_NAMES:
                continue
            prev = tokens[i - 1].value if i > 0 else None
            nxt = tokens[i + 1].value if i + 1 < n else None
            if prev != "::" and nxt != "::":
                # `using namespace detail;` also refers to an eliminated
                # first-party detail namespace even without a `::`.
                if prev == "namespace" and i >= 2 and tokens[i - 2].value == "using":
                    self._add_rule_finding(
                        rel, tok.line, tok.col, tok.value, "detail-namespace-reference",
                        "first-party detail namespaces are prohibited; move the declaration to the owning domain namespace",
                    )
                continue
            start = i
            while start >= 2 and tokens[start - 1].value == "::":
                if tokens[start - 2].kind == "ident":
                    start -= 2
                else:
                    start -= 1
                    break
            prev_idx = start - 1
            if prev_idx >= 0 and tokens[prev_idx].value == "namespace":
                if not (prev_idx >= 1 and tokens[prev_idx - 1].value == "using"):
                    # Declarations are reported by the namespace scanner.
                    continue
            first_idx = start
            if first_idx < n and tokens[first_idx].value == "::":
                first_idx += 1
            root = tokens[first_idx].value if first_idx < n and tokens[first_idx].kind == "ident" else ""
            if root in EXTERNAL_NAMESPACES:
                continue
            self._add_rule_finding(
                rel, tok.line, tok.col, tok.value, "detail-namespace-reference",
                "first-party detail namespaces are prohibited; use the owning domain namespace or an anonymous namespace",
            )

    # ------------------------------------------------------------------
    # CMake namespaced targets and aliases
    # ------------------------------------------------------------------
    def _check_cmake_targets(self):
        cmake_files: list[Path] = []
        root_cmake = self.root / "CMakeLists.txt"
        if root_cmake.is_file():
            cmake_files.append(root_cmake)
        for scope in ("cmake", "tests"):
            base = self.root / scope
            if base.is_dir():
                for p in sorted(base.rglob("*.cmake")):
                    if p.is_file():
                        cmake_files.append(p)

        occurrences: list[tuple[str, int, int, str]] = []
        for p in sorted(set(cmake_files)):
            rel = str(p.relative_to(self.root))
            raw = p.read_text(encoding="utf-8")
            stripped = _strip_cmake_comments(raw)
            for match in re.finditer(
                r"\badd_(?:library|executable)\s*\(\s*([A-Za-z0-9_:]+)\s+ALIAS\s+([A-Za-z0-9_:]+)",
                stripped,
            ):
                alias = match.group(1)
                if "::" in alias:
                    self.cmake_aliases.add(alias)
            for match in re.finditer(
                r"(?<![A-Za-z0-9_])((?:ct|CT)::[A-Za-z0-9_]+)", stripped
            ):
                name = match.group(1)
                line, col = _line_col(stripped, match.start())
                occurrences.append((rel, line, col, name))

        domain_names = sorted(
            {
                namespace[4:]
                for namespace in self.cpp_namespaces
                if namespace.startswith("CT::") and "::" not in namespace[4:]
            },
            key=lambda value: (-len(value), value),
        )
        for rel, line, col, name in occurrences:
            if name.startswith("ct::"):
                self._add_rule_finding(
                    rel, line, col, name, "cmake-target-namespace-case",
                    "first-party CMake namespaced targets and aliases must use root namespace 'CT::' and PascalCase domain naming",
                )
                continue
            component = name[4:]
            if not PASCAL_RE.match(component):
                self._add_rule_finding(
                    rel, line, col, name, "cmake-target-case",
                    "first-party CMake namespaced target names must use PascalCase/PascalCase acronym components",
                )
            else:
                acronym_message = check_acronyms(component, "pascal")
                if acronym_message:
                    self._add_rule_finding(
                        rel, line, col, name, "cmake-target-case",
                        f"first-party CMake namespaced target name violates acronym capitalization: {acronym_message}",
                    )
            lower_component = component.lower()
            matching_domain = next(
                (domain for domain in domain_names if lower_component.startswith(domain.lower())),
                None,
            )
            if matching_domain is not None and not component.startswith(matching_domain):
                self._add_rule_finding(
                    rel, line, col, name, "cmake-target-consistency",
                    f"CMake target '{name}' must match C++ domain namespace 'CT::{matching_domain}' capitalization",
                )
            if name not in self.cmake_aliases:
                self._add_rule_finding(
                    rel, line, col, name, "cmake-target-unknown",
                    "first-party CMake namespaced target/alias reference must match a declared CMakeLists.txt alias",
                )

    # ------------------------------------------------------------------
    # Pre-scan type names and template parameter names
    # ------------------------------------------------------------------
    def _collect_known_types(self, tokens: list[Token]):
        pairs = build_pairs(tokens)
        n = len(tokens)
        for i, tok in enumerate(tokens):
            v = tok.value
            if v in ("class", "struct", "union"):
                j = i + 1
                # skip attributes
                while j < n and tokens[j].value == "[" and j in pairs:
                    j = pairs[j] + 1
                if j < n and tokens[j].kind == "ident" and tokens[j].value not in KEYWORDS:
                    # Distinguish `class Foo` from `enum class Foo` (enum name collected too).
                    if i > 0 and tokens[i - 1].value == "enum":
                        self.known_types.add(tokens[j].value)
                    else:
                        self.known_types.add(tokens[j].value)
            elif v == "enum":
                j = i + 1
                if j < n and tokens[j].value == "class":
                    j += 1
                elif j < n and tokens[j].value == "struct":
                    j += 1
                if j < n and tokens[j].kind == "ident" and tokens[j].value not in KEYWORDS:
                    self.known_types.add(tokens[j].value)
            elif v == "concept":
                if i + 1 < n and tokens[i + 1].kind == "ident":
                    self.known_types.add(tokens[i + 1].value)
            elif v == "using" and i + 2 < n:
                if tokens[i + 1].kind == "ident" and tokens[i + 2].value == "=":
                    self.known_types.add(tokens[i + 1].value)
            elif v == "typedef":
                j = i + 1
                last_ident = None
                while j < n and tokens[j].value != ";":
                    if tokens[j].kind == "ident" and tokens[j].value not in KEYWORDS:
                        last_ident = tokens[j].value
                    j += 1
                if last_ident:
                    self.known_types.add(last_ident)
            elif v == "template" and i + 1 < n and tokens[i + 1].value == "<":
                close = find_matching_angle(tokens, i + 1, n)
                if close is not None:
                    for a, b in split_top_level(tokens, i + 2, close, pairs, ","):
                        seg_tokens = tokens[a:b]
                        if not seg_tokens:
                            continue
                        # Drop default argument.
                        top = []
                        depth = 0
                        for st in seg_tokens:
                            if st.value in ("<", "("):
                                depth += 1
                            elif st.value in (">", ")"):
                                depth = max(0, depth - 1)
                            if st.value == "=" and depth == 0:
                                break
                            top.append(st)
                        candidates = []
                        adepth = pdepth = 0
                        for st in top:
                            if st.value == "<":
                                adepth += 1
                            elif st.value == ">":
                                adepth = max(0, adepth - 1)
                            elif st.value == "(":
                                pdepth += 1
                            elif st.value == ")":
                                pdepth = max(0, pdepth - 1)
                            elif (
                                st.kind == "ident"
                                and st.value not in KEYWORDS
                                and adepth == 0
                                and pdepth == 0
                            ):
                                candidates.append(st.value)
                        if candidates:
                            self.known_types.add(candidates[-1])

    # ------------------------------------------------------------------
    # Macros
    # ------------------------------------------------------------------
    def _check_macros(self, rel: str):
        for path, macro in self.macros:
            if path != rel:
                continue
            if macro.name.startswith("__") and macro.name.endswith("__"):
                continue
            tok = Token(macro.name, macro.line, macro.col, "ident")
            check_name(rel, tok, "macro", "upper", self.findings, self.exceptions)
            for param in macro.params:
                if not re.match(r"^[A-Za-z_][A-Za-z0-9_]*$", param):
                    continue
                ptok = Token(param, macro.line, macro.col, "ident")
                check_name(rel, ptok, "macro-parameter", "lower", self.findings, self.exceptions)

    # ------------------------------------------------------------------
    # Template parameters
    # ------------------------------------------------------------------
    def _check_template_params(self, rel: str, tokens: list[Token], start: int, end: int):
        if start >= end or tokens[start].value != "<":
            return
        close = find_matching_angle(tokens, start, end)
        if close is None:
            return
        # Need matching ()/[]/{} for splitting nested defaults; build local pairs.
        pairs = build_pairs(tokens[:end])
        for a, b in split_top_level(tokens, start + 1, close, pairs, ","):
            seg = tokens[a:b]
            if not seg:
                continue
            # Drop default argument at depth zero.
            top = []
            angle = paren = bracket = 0
            for st in seg:
                v = st.value
                if v == "<":
                    angle += 1
                elif v == ">":
                    angle = max(0, angle - 1)
                elif v == "(":
                    paren += 1
                elif v == ")":
                    paren = max(0, paren - 1)
                elif v == "[":
                    bracket += 1
                elif v == "]":
                    bracket = max(0, bracket - 1)
                elif (
                    v == "="
                    and angle == 0
                    and paren == 0
                    and bracket == 0
                ):
                    break
                top.append(st)
            candidates = []
            angle = paren = bracket = 0
            for st in top:
                v = st.value
                if v == "<":
                    angle += 1
                elif v == ">":
                    angle = max(0, angle - 1)
                elif v == "(":
                    paren += 1
                elif v == ")":
                    paren = max(0, paren - 1)
                elif v == "[":
                    bracket += 1
                elif v == "]":
                    bracket = max(0, bracket - 1)
                elif (
                    st.kind == "ident"
                    and st.value not in KEYWORDS
                    and angle == 0
                    and paren == 0
                    and bracket == 0
                ):
                    candidates.append(st)
            if not candidates:
                continue
            name_tok = candidates[-1]
            check_name(rel, name_tok, "template-parameter", "pascal", self.findings, self.exceptions)

    # ------------------------------------------------------------------
    # Declarator extraction
    # ------------------------------------------------------------------
    def _extract_declarator_names(
        self, tokens: list[Token], start: int, end: int, pairs
    ):
        """Extract declared ordinary variable/field names from a statement.

        Returns (names, specifiers) where names is a list of Token and
        specifiers is the set of leading statement specifier keywords.
        """
        i = start
        specifiers: set[str] = set()
        # Strip leading attributes and specifiers.
        while i < end:
            v = tokens[i].value
            if v == "[" and i + 1 < end and tokens[i + 1].value == "[":
                j = i
                while j < end and tokens[j].value == "]":
                    j += 1
                # Find matching ]] using pairs if possible.
                if i in pairs and pairs[i] + 1 < end and tokens[pairs[i] + 1].value == "]":
                    i = pairs[pairs[i] + 1] + 1
                    continue
                break
            if v in SPECIFIER_KEYWORDS:
                specifiers.add(v)
                i += 1
                continue
            break
        # Strip decltype(...) as a type prefix.
        while i < end and tokens[i].value == "decltype":
            i += 1
            if i < end and tokens[i].value == "(" and i in pairs:
                i = pairs[i] + 1
        # Structured binding declarator, optionally preceded by `auto`,
        # cv-qualifiers and reference markers (`const auto& [a, b] = ...`).
        sb_i = i
        while sb_i < end and (
            tokens[sb_i].value
            in (
                "auto",
                "const",
                "volatile",
                "&",
                "&&",
                "*",
                "bool",
                "char",
                "char8_t",
                "char16_t",
                "char32_t",
                "double",
                "float",
                "int",
                "long",
                "short",
                "signed",
                "unsigned",
                "wchar_t",
            )
        ):
            sb_i += 1
        if sb_i < end and tokens[sb_i].value == "[":
            close = pairs.get(sb_i)
            if close is not None and close < end:
                names = []
                for k in range(sb_i + 1, close):
                    if tokens[k].kind == "ident" and tokens[k].value not in KEYWORDS:
                        names.append(tokens[k])
                return names, specifiers
        # No content left.
        if i >= end:
            return [], specifiers
        # Function pointer / pointer-to-member declarator: ( * name )
        # Only match a parenthesized declarator in the declarator prefix, not
        # a call argument such as `f(*pointer, value)`, `std::move(*ptr)` or
        # a direct-initialization call `Foo value(&argument)`.
        fp_names: list[Token] = []
        fp_cut = end
        angle = paren = bracket = brace = 0
        for idx in range(i, end):
            val = tokens[idx].value
            if val == "(":
                paren += 1
            elif val == ")":
                paren = max(0, paren - 1)
            elif val == "[":
                bracket += 1
            elif val == "]":
                bracket = max(0, bracket - 1)
            elif val == "{":
                brace += 1
            elif val == "}":
                brace = max(0, brace - 1)
            elif val == "<":
                angle += 1
            elif val == ">":
                angle = max(0, angle - 1)
            elif (
                val in ("=", ":")
                and angle == 0
                and paren == 0
                and bracket == 0
                and brace == 0
            ):
                fp_cut = idx
                break
        k = i
        while k < fp_cut:
            v = tokens[k].value
            if v == "(" and k in pairs:
                close = pairs[k]
                inner = tokens[k + 1 : min(close, fp_cut)]
                if inner and inner[0].value in ("*", "&", "^", "&&"):
                    # A preceding identifier followed by another type token
                    # means a direct-initialization call (`Foo value(&arg)`),
                    # not a function-pointer declarator (`Foo (*fp)`).
                    prev_idx = k - 1
                    direct_init = False
                    if (
                        prev_idx >= i
                        and tokens[prev_idx].kind == "ident"
                        and tokens[prev_idx].value not in KEYWORDS
                    ):
                        if prev_idx - 1 >= i and (
                            tokens[prev_idx - 1].kind == "ident"
                            or tokens[prev_idx - 1].value in (">", "*", "&")
                        ):
                            direct_init = True
                    if not direct_init:
                        rest = [
                            st
                            for st in inner[1:]
                            if st.value not in ("const", "volatile", "noexcept")
                        ]
                        if (
                            len(rest) == 1
                            and rest[0].kind == "ident"
                            and rest[0].value not in KEYWORDS
                        ):
                            fp_names.append(rest[0])
                        elif (
                            len(rest) == 3
                            and rest[0].kind == "ident"
                            and rest[1].value == "::"
                            and rest[2].kind == "ident"
                            and rest[2].value not in KEYWORDS
                        ):
                            fp_names.append(rest[2])
            k += 1
        # Collect top-level identifier candidates from the declarator prefix
        # only; initializers, bitfield widths and braced initializers start at
        # top-level `=`, `:` or `{` and must not contribute names.
        candidates: list[tuple[int, Token]] = []
        angle = paren = bracket = brace = 0
        k = i
        while k < end:
            v = tokens[k].value
            if v == "(":
                paren += 1
            elif v == ")":
                paren = max(0, paren - 1)
            elif v == "[":
                bracket += 1
            elif v == "]":
                bracket = max(0, bracket - 1)
            elif v == "{":
                if angle == 0 and paren == 0 and bracket == 0 and brace == 0:
                    break
                brace += 1
            elif v == "}":
                brace = max(0, brace - 1)
            elif v == "<":
                angle += 1
            elif v == ">":
                angle = max(0, angle - 1)
            elif (
                v in ("=", ":")
                and angle == 0
                and paren == 0
                and bracket == 0
                and brace == 0
            ):
                break
            elif (
                tokens[k].kind == "ident"
                and angle == 0
                and paren == 0
                and bracket == 0
                and brace == 0
            ):
                prev = tokens[k - 1].value if k > start else ""
                nxt = tokens[k + 1].value if k + 1 < end else ""
                if (
                    v not in KEYWORDS
                    and prev not in ("::", ".", "->")
                    and nxt not in ("::", ".", "->")
                    and not v.startswith(EXTERNAL_PREFIXES)
                ):
                    candidates.append((k, tokens[k]))
            k += 1
        # Remove leading type candidate(s).
        names: list[Token] = []
        if candidates:
            first_idx, first_tok = candidates[0]
            next_idx = first_idx + 1
            next_value = tokens[next_idx].value if next_idx < end else ""
            is_type = False
            if first_tok.value in self.known_types:
                is_type = True
            elif next_value in ("*", "&", "&&", "<") or (
                next_idx < end and tokens[next_idx].kind == "ident"
            ):
                # `Foo x` or `Foo* x`; a relative decltype/auto/builtin
                # prefix was already consumed as keyword, so this candidate
                # is a user type name.
                if len(candidates) >= 2:
                    is_type = True
            if is_type:
                candidates = candidates[1:]
            # If ANY candidate is preceded by a builtin/auto type keyword,
            # the first remaining candidate starts the declarators.
            for _, tok in candidates:
                names.append(tok)
        if fp_names:
            return fp_names, specifiers
        return names, specifiers

    def _parse_param_names(self, tokens: list[Token], start: int, end: int, pairs):
        names: list[Token] = []
        for a, b in split_top_level(tokens, start, end, pairs, ","):
            seg = tokens[a:b]
            if not seg:
                continue
            # Skip default value at top-level.
            top = []
            angle = paren = bracket = brace = 0
            for st in seg:
                v = st.value
                if v == "<":
                    angle += 1
                elif v == ">":
                    angle = max(0, angle - 1)
                elif v == "(":
                    paren += 1
                elif v == ")":
                    paren = max(0, paren - 1)
                elif v == "[":
                    bracket += 1
                elif v == "]":
                    bracket = max(0, bracket - 1)
                elif v == "{":
                    brace += 1
                elif v == "}":
                    brace = max(0, brace - 1)
                elif v == "=" and angle == 0 and paren == 0 and bracket == 0 and brace == 0:
                    break
                top.append(st)
            if not top or (len(top) == 1 and top[0].value == "void"):
                continue
            # Unnamed `...` parameter pack is allowed.
            if all(t.kind == "punct" for t in top):
                continue
            local_pairs = build_pairs(top)
            extracted, _ = self._extract_declarator_names(top, 0, len(top), local_pairs)
            if extracted:
                names.append(extracted[-1])
        return names

    # ------------------------------------------------------------------
    # Container scanner (file, namespace, class, struct, union)
    # ------------------------------------------------------------------
    def _scan_container(
        self,
        rel: str,
        tokens: list[Token],
        start: int,
        end: int,
        pairs,
        kind: str,
        class_name: str | None,
        access: str,
        namespace_path: tuple[str, ...] = (),
    ):
        i = start
        while i < end:
            v = tokens[i].value
            if v == ";":
                i += 1
                continue
            if v == "[" and i + 1 < end and tokens[i + 1].value == "[":
                # Attribute group [[...]]
                j = i
                # Find matching closing ']]'
                while j < end:
                    if tokens[j].value == "[" and j in pairs:
                        close = pairs[j]
                        if close + 1 < end and tokens[close + 1].value == "]":
                            j = close + 2
                            break
                        j = close + 1
                        continue
                    j += 1
                if j > i:
                    i = j
                    continue
            if kind in ("class", "struct", "union") and v in (
                "public",
                "private",
                "protected",
            ):
                if i + 1 < end and tokens[i + 1].value == ":":
                    access = v
                    i += 2
                    continue
            if v == "namespace":
                j = i + 1
                if j < end and tokens[j].value == "inline":
                    j += 1
                # Namespace alias `namespace foo = ...;`
                if j + 1 < end and tokens[j].kind == "ident" and tokens[j + 1].value == "=":
                    check_name(rel, tokens[j], "namespace", "pascal", self.findings, self.exceptions)
                    if tokens[j].value in DETAIL_NAMESPACE_NAMES:
                        self._add_rule_finding(
                            rel, tokens[j].line, tokens[j].col, tokens[j].value, "detail-namespace",
                            "first-party detail namespaces are prohibited; use the owning domain namespace or an anonymous namespace",
                        )
                    i = self._skip_to_semicolon(tokens, j, end, pairs)
                    continue
                segments: list[Token] = []
                while j < end and tokens[j].value not in ("{", ";"):
                    if tokens[j].kind == "ident" and tokens[j].value not in KEYWORDS:
                        segments.append(tokens[j])
                    j += 1
                is_external = bool(segments and segments[0].value in EXTERNAL_NAMESPACES)
                namespace_path_for_body = namespace_path
                if not is_external:
                    full_path = list(namespace_path)
                    for seg in segments:
                        check_name(rel, seg, "namespace", "pascal", self.findings, self.exceptions)
                        if seg.value in DETAIL_NAMESPACE_NAMES:
                            self._add_rule_finding(
                                rel, seg.line, seg.col, seg.value, "detail-namespace",
                                "first-party detail namespaces are prohibited; move declarations to the owning domain namespace or anonymous namespace",
                            )
                        full_path.append(seg.value)
                    if segments:
                        self.cpp_namespaces.add("::".join(full_path))
                    namespace_path_for_body = tuple(full_path)
                if j < end and tokens[j].value == "{" and j in pairs:
                    close = pairs[j]
                    if not is_external:
                        self._scan_container(
                            rel,
                            tokens,
                            j + 1,
                            close,
                            pairs,
                            kind="namespace",
                            class_name=None,
                            access="public",
                            namespace_path=namespace_path_for_body,
                        )
                    i = close + 1
                    continue
                i = j + 1
                continue
            if v == "inline" and i + 1 < end and tokens[i + 1].value == "namespace":
                i += 1
                continue
            if v == "extern" and i + 1 < end and tokens[i + 1].kind == "punct":
                # extern "C" { ... } or extern "C" declaration: preserve
                # external-interface identifiers.
                j = i + 1
                while j < end and tokens[j].value not in ("{", ";"):
                    j += 1
                if j < end and tokens[j].value == "{" and j in pairs:
                    i = pairs[j] + 1
                    continue
                i = self._skip_to_semicolon(tokens, i, end, pairs)
                continue
            if v == "template":
                if i + 1 < end and tokens[i + 1].value == "<":
                    close = find_matching_angle(tokens, i + 1, end)
                    if close is not None:
                        self._check_template_params(rel, tokens, i + 1, end)
                        i = close + 1
                        continue
                i += 1
                continue
            if v in ("class", "struct", "union"):
                i = self._handle_class_or_union(
                    rel, tokens, i, end, pairs, kind, class_name, access
                )
                continue
            if v == "enum":
                i = self._handle_enum(rel, tokens, i, end, pairs)
                continue
            if v == "concept":
                if i + 1 < end and tokens[i + 1].kind == "ident":
                    check_name(
                        rel,
                        tokens[i + 1],
                        "concept",
                        "pascal",
                        self.findings,
                        self.exceptions,
                    )
                i = self._skip_to_semicolon(tokens, i, end, pairs)
                continue
            if v == "using":
                if i + 2 < end and tokens[i + 1].kind == "ident" and tokens[i + 2].value == "=":
                    check_name(
                        rel,
                        tokens[i + 1],
                        "type",
                        "pascal",
                        self.findings,
                        self.exceptions,
                    )
                i = self._skip_to_semicolon(tokens, i, end, pairs)
                continue
            if v == "typedef":
                semi = self._find_statement_semicolon(tokens, i, end, pairs)
                last_ident = None
                for k in range(i + 1, semi):
                    if tokens[k].kind == "ident" and tokens[k].value not in KEYWORDS:
                        last_ident = tokens[k]
                if last_ident is not None:
                    check_name(
                        rel,
                        last_ident,
                        "type",
                        "pascal",
                        self.findings,
                        self.exceptions,
                    )
                i = semi + 1
                continue
            if v == "friend":
                # Friend declarations still declare first-party functions or
                # refer to existing types; parse the following declaration.
                i += 1
                continue
            if v == "static_assert":
                i = self._skip_to_semicolon(tokens, i, end, pairs)
                continue
            if v in ("requires",):
                i += 1
                continue
            # General declaration / function definition starting at i.
            i = self._handle_general_declaration(
                rel, tokens, i, end, pairs, kind, class_name, access
            )

    def _skip_to_semicolon(self, tokens, start, end, pairs):
        i = start
        while i < end:
            v = tokens[i].value
            if v == ";" :
                return i + 1
            if v in ("(", "[", "{") and i in pairs:
                i = pairs[i] + 1
                continue
            i += 1
        return end

    def _find_statement_semicolon(self, tokens, start, end, pairs):
        i = start
        while i < end:
            v = tokens[i].value
            if v == ";":
                return i
            if v in ("(", "[", "{") and i in pairs:
                i = pairs[i] + 1
                continue
            i += 1
        return end

    def _handle_class_or_union(
        self, rel, tokens, i, end, pairs, kind, enclosing_class, access
    ):
        keyword = tokens[i].value
        j = i + 1
        # Skip attribute groups.
        while j < end and tokens[j].value == "[":
            if j in pairs and pairs[j] + 1 < end and tokens[pairs[j] + 1].value == "]":
                j = pairs[pairs[j] + 1] + 1
            else:
                break
        name_tok = None
        if j < end and tokens[j].kind == "ident" and tokens[j].value not in KEYWORDS:
            name_tok = tokens[j]
            check_name(
                rel,
                name_tok,
                "type",
                "pascal",
                self.findings,
                self.exceptions,
            )
            j += 1
        # Find body '{' or terminating ';' at top-level.
        while j < end and tokens[j].value not in ("{", ";"):
            if tokens[j].value in ("(", "[") and j in pairs:
                j = pairs[j] + 1
                continue
            j += 1
        if j >= end or tokens[j].value == ";":
            return j + 1 if j < end else end
        body_close = pairs.get(j)
        if body_close is None:
            return end
        cls_name = name_tok.value if name_tok else None
        default_access = "private" if keyword == "class" else "public"
        self._scan_container(
            rel,
            tokens,
            j + 1,
            body_close,
            pairs,
            kind="class",
            class_name=cls_name,
            access=default_access,
        )
        return body_close + 1

    def _handle_enum(self, rel, tokens, i, end, pairs):
        j = i + 1
        if j < end and tokens[j].value in ("class", "struct"):
            j += 1
        if j < end and tokens[j].kind == "ident" and tokens[j].value not in KEYWORDS:
            check_name(
                rel,
                tokens[j],
                "enum",
                "pascal",
                self.findings,
                self.exceptions,
            )
            j += 1
        # Skip optional underlying type and attributes to body/semicolon.
        while j < end and tokens[j].value not in ("{", ";"):
            if tokens[j].value in ("(", "[") and j in pairs:
                j = pairs[j] + 1
                continue
            j += 1
        if j >= end or tokens[j].value == ";":
            return j + 1 if j < end else end
        close = pairs.get(j)
        if close is None:
            return end
        # Enumerators separated by commas at top level.
        a = j + 1
        k = a
        angle = paren = bracket = brace = 0
        item_start = a
        while k <= close:
            v = tokens[k].value if k < close else ","
            if k < close:
                if v == "(":
                    paren += 1
                elif v == ")":
                    paren = max(0, paren - 1)
                elif v == "[":
                    bracket += 1
                elif v == "]":
                    bracket = max(0, bracket - 1)
                elif v == "{":
                    brace += 1
                elif v == "}":
                    brace = max(0, brace - 1)
                elif v == "<":
                    angle += 1
                elif v == ">":
                    angle = max(0, angle - 1)
            if v == "," and paren == 0 and bracket == 0 and brace == 0 and angle == 0:
                # Find first identifier before '=' in this item.
                p = item_start
                while p < k and tokens[p].value != "=":
                    if tokens[p].kind == "ident" and tokens[p].value not in KEYWORDS:
                        check_name(
                            rel,
                            tokens[p],
                            "enumerator",
                            "pascal",
                            self.findings,
                            self.exceptions,
                        )
                        break
                    p += 1
                item_start = k + 1
            k += 1
        return close + 1

    def _handle_general_declaration(
        self, rel, tokens, i, end, pairs, kind, class_name, access
    ):
        # Find the declaration header/terminator and detect a function
        # declarator.
        j = i
        header_end = None
        brace_body = None
        while j < end:
            v = tokens[j].value
            if v in ("(", "[") and j in pairs:
                j = pairs[j] + 1
                continue
            if v == "{":
                # Determine whether this brace is the function body or a
                # braced initializer / nested type body.
                fn = self._find_function_in_header(tokens, i, j, pairs)
                if fn is not None:
                    # If this is a constructor initializer-list braced member
                    # initializer, advance over it and keep scanning for body.
                    name_idx, param_open, param_close = fn
                    if (
                        kind == "class"
                        and class_name is not None
                        and tokens[name_idx].value == class_name
                        and j > 0
                        and tokens[j - 1].value in ("=", ",", ":", "{")
                    ):
                        if j in pairs:
                            j = pairs[j] + 1
                            continue
                    if j in pairs:
                        brace_body = j
                        header_end = j
                        break
                if j in pairs:
                    j = pairs[j] + 1
                    continue
            if v == ";":
                header_end = j
                break
            if v == "}":
                header_end = j
                break
            j += 1
        if header_end is None:
            return end
        header_end_for_fn = brace_body if brace_body is not None else header_end
        fn = self._find_function_in_header(tokens, i, header_end_for_fn, pairs)
        if fn is not None:
            name_idx, param_open, param_close = fn
            name_tok = tokens[name_idx]
            is_ctor_dtor = False
            if name_tok.value == "main":
                is_ctor_dtor = True
            if name_idx > 0 and tokens[name_idx - 1].value == "~":
                is_ctor_dtor = True
            if (
                name_idx >= 2
                and tokens[name_idx - 1].value == "::"
                and tokens[name_idx - 2].kind == "ident"
                and tokens[name_idx - 2].value == name_tok.value
            ):
                is_ctor_dtor = True
            if kind == "class" and class_name is not None and name_tok.value == class_name:
                is_ctor_dtor = True
            if not is_ctor_dtor:
                check_name(
                    rel,
                    name_tok,
                    "method" if kind == "class" else "function",
                    "pascal",
                    self.findings,
                    self.exceptions,
                )
            # Parse parameters.
            param_names = self._parse_param_names(
                tokens, param_open + 1, param_close, pairs
            )
            for nt in param_names:
                check_name(
                    rel,
                    nt,
                    "parameter",
                    "lower",
                    self.findings,
                    self.exceptions,
                )
            if brace_body is not None and brace_body in pairs:
                body_close = pairs[brace_body]
                self._scan_function_body(rel, tokens, brace_body + 1, body_close, pairs)
                return body_close + 1
            return header_end + 1
        # Not a function: declaration statement.
        names, specifiers = self._extract_declarator_names(
            tokens, i, header_end, pairs
        )
        if names:
            is_constant = (
                "constexpr" in specifiers
                or "consteval" in specifiers
                or (
                    "static" in specifiers
                    and "const" in specifiers
                )
            )
            for nt in names:
                if kind == "class":
                    if is_constant:
                        check_name(
                            rel,
                            nt,
                            "constant",
                            "pascal",
                            self.findings,
                            self.exceptions,
                        )
                    else:
                        if access == "public":
                            check_name(
                                rel,
                                nt,
                                "public-member",
                                "lower",
                                self.findings,
                                self.exceptions,
                                trailing_underscore_rule="forbid",
                            )
                        elif access == "private":
                            check_name(
                                rel,
                                nt,
                                "private-member",
                                "lower",
                                self.findings,
                                self.exceptions,
                                trailing_underscore_rule="require",
                            )
                        else:
                            check_name(
                                rel,
                                nt,
                                "protected-member",
                                "lower",
                                self.findings,
                                self.exceptions,
                                trailing_underscore_rule="require",
                            )
                else:
                    if kind in ("file", "namespace") and (
                        "constexpr" in specifiers or "const" in specifiers
                    ):
                        is_constant = True
                    if is_constant:
                        check_name(
                            rel,
                            nt,
                            "constant",
                            "pascal",
                            self.findings,
                            self.exceptions,
                        )
                    else:
                        check_name(
                            rel,
                            nt,
                            "variable",
                            "lower",
                            self.findings,
                            self.exceptions,
                        )
        # If this declarator has a braced initializer followed by more
        # declarations, advance past the semicolon.
        if brace_body is not None and brace_body in pairs:
            # Skip to semicolon after brace.
            k = pairs[brace_body] + 1
            while k < end and tokens[k].value != ";":
                if tokens[k].value in ("(", "[", "{") and k in pairs:
                    k = pairs[k] + 1
                    continue
                k += 1
            return k + 1
        return header_end + 1

    def _find_function_in_header(self, tokens, start, end, pairs):
        """Returns (name_index, param_open, param_close) if header declares a function."""
        # Locate a top-level '(' that is a parameter list.
        angle = 0
        i = start
        # Skip attributes/specifiers; find candidate identifier followed by '('.
        while i < end:
            v = tokens[i].value
            if v == "=" and angle == 0:
                # A top-level initializer ends the declarator; calls inside it
                # are expressions, not function declarations.
                break
            if v == "<":
                angle += 1
                i += 1
                continue
            if v == ">":
                angle = max(0, angle - 1)
                i += 1
                continue
            if angle > 0:
                i += 1
                continue
            if v == "(":
                close = pairs.get(i)
                if close is None or close >= end:
                    return None
                # Check preceding token.
                if i > start:
                    prev = tokens[i - 1]
                    if prev.kind == "ident" and prev.value not in KEYWORDS:
                        # Exclude keywords/casts/operators/declarators.
                        before_prev = tokens[i - 2].value if i - 2 >= start else ""
                        if before_prev in (
                            "operator",
                            "decltype",
                            "noexcept",
                            "sizeof",
                            "alignof",
                            "alignas",
                            "requires",
                            "static_assert",
                            "if",
                            "for",
                            "while",
                            "switch",
                            "catch",
                            "return",
                        ):
                            i = close + 1
                            continue
                        # Exclude function pointer declarator `(*name)`.
                        if before_prev == "(":
                            i = close + 1
                            continue
                        # `operator` function names.
                        if before_prev == "operator" or prev.value in (
                            "operator",
                            "decltype",
                        ):
                            i = close + 1
                            continue
                        # Exclude member calls `object.method()` / `p->method()`.
                        if before_prev in (".", "->"):
                            i = close + 1
                            continue
                        # Exclude calls through template-qualified expressions
                        # such as `std::numeric_limits<T>::max()`, while still
                        # accepting out-of-line definitions `void A::B::f()`.
                        if before_prev == "::":
                            if not (
                                i >= 3
                                and tokens[i - 3].kind == "ident"
                                and tokens[i - 3].value not in KEYWORDS
                            ):
                                i = close + 1
                                continue
                        return (i - 1, i, close)
                i = close + 1
                continue
            if v == "[" and i in pairs:
                i = pairs[i] + 1
                continue
            i += 1
        return None

    # ------------------------------------------------------------------
    # Function body scanner: locals, lambdas, structured bindings
    # ------------------------------------------------------------------
    def _scan_function_body(self, rel, tokens, start, end, pairs):
        stmt_start = True
        i = start
        while i < end:
            v = tokens[i].value
            # Attribute group at statement start (keep statement state).
            if (
                v == "["
                and i + 1 < end
                and tokens[i + 1].value == "["
                and i in pairs
            ):
                outer_close = pairs[i]
                if (
                    outer_close + 1 < end
                    and tokens[outer_close + 1].value == "]"
                ):
                    i = outer_close + 2
                    continue
            # Lambda capture/parameter detection.
            if v == "[":
                close = pairs.get(i)
                if close is not None and close < end:
                    prev = tokens[i - 1].value if i > start else ";"
                    is_lambda = (
                        prev not in ("auto", "const", "volatile", "&", "&&")
                        and i > start
                        and tokens[i - 1].kind != "ident"
                        or prev in ("=", "(", ",", "{", "}", ";", ":", "return", "?", "&&", "||")
                    )
                    if is_lambda:
                        is_lambda = self._is_lambda_capture(tokens, close + 1, end, pairs)
                    if is_lambda:
                        self._check_lambda_captures(rel, tokens, i + 1, close, pairs)
                        after = close + 1
                        # Skip optional template parameter list and lambda
                        # specifiers before the parameter list.
                        while after < end and tokens[after].value in (
                            "mutable",
                            "constexpr",
                            "consteval",
                            "noexcept",
                        ):
                            after += 1
                            if after < end and tokens[after].value == "(" and after in pairs:
                                after = pairs[after] + 1
                        if after < end and tokens[after].value == "<":
                            angle_close = find_matching_angle(tokens, after, end)
                            if angle_close is not None:
                                after = angle_close + 1
                        if after < end and tokens[after].value == "(":
                            pclose = pairs.get(after)
                            if pclose is not None and pclose < end:
                                for nt in self._parse_param_names(
                                    tokens, after + 1, pclose, pairs
                                ):
                                    check_name(
                                        rel,
                                        nt,
                                        "parameter",
                                        "lower",
                                        self.findings,
                                        self.exceptions,
                                    )
                i += 1
                continue
            # Statement-start local declaration detection.
            if stmt_start:
                if self._starts_declaration(tokens, i, end):
                    stmt_end = self._local_declaration_end(tokens, i, end, pairs)
                    specifiers_names = self._extract_declarator_names(
                        tokens, i, stmt_end, pairs
                    )
                    names, specifiers = specifiers_names
                    is_constant = (
                        "constexpr" in specifiers
                        or "consteval" in specifiers
                        or (
                            "static" in specifiers
                            and "const" in specifiers
                        )
                    )
                    for nt in names:
                        check_name(
                            rel,
                            nt,
                            "constant" if is_constant else "variable",
                            "pascal" if is_constant else "lower",
                            self.findings,
                            self.exceptions,
                        )
                stmt_start = False
            # Control statements with declarations in parens.
            if v in CONTROL_WITH_DECL and i + 1 < end and tokens[i + 1].value == "(":
                open_p = i + 1
                close_p = pairs.get(open_p)
                if close_p is not None and close_p < end:
                    # Parse declarations in header clauses (`for` init, `if` init,
                    # `catch` parameter, range-for declaration).
                    seg_end = close_p
                    a = open_p + 1
                    # For `catch`, the parameter list is one declaration.
                    if v == "catch":
                        local_pairs = build_pairs(tokens[a:seg_end])
                        extracted, _ = self._extract_declarator_names(
                            tokens, a, seg_end, pairs
                        )
                        if extracted:
                            check_name(
                                rel,
                                extracted[-1],
                                "parameter",
                                "lower",
                                self.findings,
                                self.exceptions,
                            )
                    else:
                        # Parse first clause before top-level ';' or ':'.
                        local_pairs = build_pairs(tokens[:close_p])
                        clauses = split_top_level(tokens, a, close_p, local_pairs, ";")
                        first = clauses[0]
                        colon_parts = split_top_level(
                            tokens, first[0], first[1], local_pairs, ":"
                        )
                        first_decl = colon_parts[0]
                        if self._starts_declaration(tokens, first_decl[0], first_decl[1]):
                            names, specifiers = self._extract_declarator_names(
                                tokens, first_decl[0], first_decl[1], local_pairs
                            )
                            is_constant = (
                                "constexpr" in specifiers
                                or "consteval" in specifiers
                            )
                            for nt in names:
                                check_name(
                                    rel,
                                    nt,
                                    "constant" if is_constant else "variable",
                                    "pascal" if is_constant else "lower",
                                    self.findings,
                                    self.exceptions,
                                )
                    # Advance past control header; body scanned linearly.
                    i = close_p + 1
                    stmt_start = False
                    continue
            if v in ("{", "}", ";", ":"):
                stmt_start = True
            i += 1

    def _is_lambda_capture(self, tokens, after, end, pairs):
        """Return True when tokens[after:] can follow a lambda capture."""
        while after < end:
            v = tokens[after].value
            if v in ("(", "{"):
                return True
            if v in ("mutable", "constexpr", "consteval", "noexcept"):
                after += 1
                if after < end and tokens[after].value == "(" and after in pairs:
                    after = pairs[after] + 1
                continue
            if v == "<":
                # Angle pairs are not in build_pairs; find the matching '>'.
                close = find_matching_angle(tokens, after, end)
                if close is not None:
                    after = close + 1
                    continue
                return False
            if v == "[" and after + 1 < end and tokens[after + 1].value == "[":
                close = pairs.get(after)
                if close is not None:
                    after = close + 1
                    continue
                return False
            return False
        return False

    def _check_lambda_captures(self, rel, tokens, start, end, pairs):
        for a, b in split_top_level(tokens, start, end, pairs, ","):
            seg = tokens[a:b]
            # Skip `this`, `=`, `&`, `*this`.
            if not seg:
                continue
            # Capture with initializer `name = expr` declares `name`.
            eq = None
            for idx, st in enumerate(seg):
                if st.value == "=":
                    eq = idx
                    break
            target = seg[:eq] if eq is not None else seg
            for st in target:
                if st.kind == "ident" and st.value not in KEYWORDS:
                    check_name(
                        rel,
                        st,
                        "variable",
                        "lower",
                        self.findings,
                        self.exceptions,
                    )

    def _starts_declaration(self, tokens, start, end):
        if start >= end:
            return False
        v = tokens[start].value
        if v in BUILTIN_TYPE_KEYWORDS or v in SPECIFIER_KEYWORDS:
            return True
        if v in ("struct", "class", "union", "enum", "typename"):
            return True
        if tokens[start].kind != "ident" or v in KEYWORDS:
            return False
        # Known first-party type or qualified type chain `Path::Type name`.
        # Require a plausible type start so expressions such as
        # `a && b` or `a < b` are not mistaken for declarations.
        if v in self.known_types:
            pass
        elif v.startswith(EXTERNAL_PREFIXES) or v in (
            "std",
            "entt",
            "lua",
            "Luau",
            "SDL",
        ):
            pass
        elif not v[0].isupper():
            return False
        # Qualified identifier chain followed eventually by a new identifier.
        j = start
        seen = False
        while j < end and tokens[j].kind == "ident":
            seen = True
            if j + 1 < end and tokens[j + 1].value == "::":
                j += 2
                continue
            if j + 1 < end and tokens[j + 1].value == "<":
                close = find_matching_angle(tokens, j + 1, end)
                if close is not None:
                    j = close + 1
                    break
            j += 1
            break
        # Look for declarator identifier after type chain (possibly pointers).
        k = j
        while k < end and tokens[k].value in ("*", "&", "&&", "const", "volatile"):
            k += 1
        if k < end and tokens[k].kind == "ident" and tokens[k].value not in KEYWORDS:
            return seen and tokens[k - 1].value in ("::", ">", "*", "&", "&&") or (
                seen and k > start and tokens[k - 1].kind == "ident"
            )
        return False

    def _local_declaration_end(self, tokens, start, end, pairs):
        i = start
        while i < end:
            v = tokens[i].value
            if v in (";", ":", ")"):
                return i
            if v in ("(", "[", "{") and i in pairs:
                i = pairs[i] + 1
                continue
            i += 1
        return end


def load_exceptions(path: Path | None):
    if path is None:
        return []
    if not path.is_file():
        return []
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict) or not isinstance(data.get("exceptions", []), list):
        raise SystemExit(f"Invalid naming exception manifest: {path}")
    entries = data.get("exceptions", [])
    for e in entries:
        if not isinstance(e, dict) or not e.get("reason"):
            raise SystemExit(
                f"Naming exception entries require a reason and object form in {path}"
            )
    return entries


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        default=str(Path(__file__).resolve().parents[2]),
        help="Repository root containing first-party C++ scopes",
    )
    parser.add_argument(
        "--exceptions",
        default=None,
        help="Optional JSON exception manifest (default: verification/naming/naming_exceptions.json)",
    )
    args = parser.parse_args(argv)
    root = Path(args.root).resolve()
    exceptions_path = (
        Path(args.exceptions).resolve()
        if args.exceptions
        else root / "verification" / "naming" / "naming_exceptions.json"
    )
    exceptions = load_exceptions(exceptions_path)
    verifier = Verifier(root, exceptions)
    findings = verifier.run()
    if findings:
        for finding in findings:
            print(finding.format())
        print(f"ct_naming_check: {len(findings)} violation(s) found")
        return 1
    print(
        "ct_naming_check: first-party C++ identifiers conform to naming conventions; "
        "first-party CMake namespaced targets conform to PascalCase CT conventions "
        f"({len(verifier.known_types)} declared type names, "
        f"{len(verifier.cmake_aliases)} CMake namespaced target aliases inspected)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
