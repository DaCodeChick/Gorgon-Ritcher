#!/usr/bin/env python3
"""Aggregate-only shipped-data analysis for field-event scripts.

Usage:
    python3 verification/rom/analyze_field_scripts.py \
        --rom "/path/to/Chrono Trigger (USA).sfc" \
        --corpus /path/to/chronotrigger \
        [--out report.json]

The ROM is opened read-only and identified by SHA-1.  Output is
deterministic aggregate statistics only: counts, ranges, histograms
of command ids, and dispatch-verification summaries.  No script
bytes, dialogue text, or raw dispatch tables are printed or written.

Scope: this measures what the shipped *data* permits statically
(reachability from entry points).  It is E4 ROM-content evidence,
not runtime evidence about gameplay.
"""
from __future__ import annotations

import argparse
import collections
import json
import struct
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from romlib import (Rom, RomError, parse_asm_symbols, parse_dispatch_table,
                    traverse, verify_dispatch_table)

SCRIPT_TABLE = 0xFCF9F0
SCRIPT_COUNT = 513
FIRST_WORLD = 496          # place records consulted by the converter
PLACE_RECORDS = 0xF60000   # 14-byte records
SKIPPED_US = set(range(231, 236)) | {320, 321, 322}

# US dialogue text lists: (address, count).  Specification from
# CT@f4e5f42:native/ct/tools/convert/field_scripts.py TEXT_LISTS.
TEXT_LISTS = [
    (0xD8D000, 78), (0xD8DD80, 254), (0xDEC000, 187), (0xDEE300, 145),
    (0xF6A000, 106), (0xF6B230, 144), (0xF70000, 217), (0xF701B2, 110),
    (0xF70290, 128), (0xF74900, 240), (0xF74AE0, 178), (0xF74C44, 179),
    (0xF74DAA, 187), (0xF74F20, 244), (0xF75108, 175), (0xF84650, 247),
    (0xF84850, 256), (0xF84A50, 166), (0xF9B000, 197), (0xF9B18A, 247),
    (0xFCBA00, 203), (0xFCBB96, 196), (0xFF4460, 81), (0xFF5860, 85),
    (0xFF6B00, 186), (0xFF8400, 39),
]

# Converter-side memory classification ranges (first, count), from
# CT@f4e5f42:native/ct/tools/convert/field_scripts.py MEMORY_PLACES.
# This is a conversion whitelist, not an original-runtime restriction:
# the $48-$4E handlers take a raw 24-bit address.
MEMORY_PLACES = [
    (0x002142, 1), (0x7E0105, 5), (0x7E0110, 2), (0x7E011E, 1),
    (0x7E01FA, 1), (0x7E0200, 8), (0x7E027E, 51), (0x7E0350, 1),
    (0x7E0380, 4), (0x7E04FB, 1), (0x7E0520, 60), (0x7E0BD7, 2),
    (0x7E0BE0, 1), (0x7E1100, 128), (0x7E1600, 128), (0x7E1680, 128),
    (0x7E1D1A, 4), (0x7E1D2A, 2), (0x7E1D37, 4), (0x7E1DF9, 1),
    (0x7E1E10, 1), (0x7E2000, 1024), (0x7E2600, 560), (0x7E2830, 7),
    (0x7E2837, 32), (0x7E2980, 9), (0x7E29AC, 1), (0x7E29AE, 1),
    (0x7E2A21, 1), (0x7E2C23, 48), (0x7E2C53, 3), (0x7F0000, 512),
    (0x7F0400, 384), (0x7F1521, 1),
]

UNUSED_COMMANDS = {0x01, 0x3A, 0x3D, 0x3E, 0x45, 0x46, 0x6E, 0x70,
                   0x74, 0x78, 0x79, 0x85, 0x86, 0x93, 0x9B, 0xA2,
                   0xA3, 0xA4, 0xA5, 0xBE, 0xBF, 0xC5, 0xC6, 0xDB,
                   0xE9, 0xEF, 0xF5, 0xF6, 0xF7, 0xFB, 0xFC, 0xFD}

DISPATCH_TABLES = [
    ("asm/ct/field/event_start.asm", "EventCommand", 0xC05D6E),
    ("asm/ct/field/event_special_scenes.asm", "EventSpecialCommand", 0xC0400E),
    ("asm/ct/btlgfx/screen_script.asm", "BattleGfxScreenOpcode", 0xCD16B5),
    ("asm/ct/menu/text_codes.asm", "tbl_C2EFD4", 0xC2EFD4),
    ("asm/ct/world/text_codes.asm", "TextCode", 0xC25903),
    ("asm/ct/system/object_script.asm", "SceneScriptCommands", 0xC30B74),
    ("asm/ct/battle/enemy_script_steps.asm", "BattleScriptActionCheck", 0xC1B85F),
    ("asm/ct/battle/enemy_script_steps.asm", "BattleScriptAction", 0xC1B88D),
    ("asm/ct/battle/battle_turns.asm", "BattleScriptCondition", 0xC1B80D),
    ("asm/ct/btlgfx/script_parts.asm", "BattleGfxScriptCommand", 0xC17A6B),
    ("asm/ct/sound/sound_request.asm", "SoundSongRequestTable", 0xC70AD9),
]


def classify_memory(address):
    if address & 0xFFFF < 0x2000 and address >> 16 < 0x40:
        address = 0x7E0000 | (address & 0xFFFF)
    for idx, (first, count) in enumerate(MEMORY_PLACES):
        if first <= address < first + count:
            return idx
    return None


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", required=True)
    ap.add_argument("--corpus", required=True)
    ap.add_argument("--out", default=None)
    args = ap.parse_args(argv)

    rom = Rom(args.rom)
    report = {
        "sha1": rom.sha1,
        "size": len(rom.data),
        "header": rom.header(),
        "checksum": rom.validate_checksum(),
    }

    # World-record pointer table (supplemental registration check).
    world = rom.u16_list(0xC6FD00, 8)
    report["world_record_table"] = {
        "entries_low16": [f"{v:04X}" for v in world],
        "strides": [world[i + 1] - world[i] for i in range(len(world) - 1)],
        "strictly_increasing": all(world[i] < world[i + 1] for i in range(len(world) - 1)),
    }

    # Dispatch tables.
    symbols = parse_asm_symbols(args.corpus)
    dispatch = []
    for relpath, label, address in DISPATCH_TABLES:
        names = parse_dispatch_table(args.corpus, relpath, label)
        rep = verify_dispatch_table(rom, address, names, symbols)
        dispatch.append({
            "label": label, "address": f"{address:06X}",
            "entries": rep["entries"], "matches": rep["matches"],
            "mismatches": len(rep["mismatches"]),
            "unknown_symbols": len(rep["unknown_symbols"]),
            "distinct_handlers": rep["distinct_handlers"],
            "next_address": f"{rep['next_address']:06X}",
            "next_address_is_symbol": rep["next_address"] in symbols.values(),
        })
    # The aggregate is computed from the per-table results, never
    # stated by hand: sum of entries and sum of matches must agree
    # table by table, and the total is derived, not transcribed.
    report["dispatch_tables"] = dispatch
    report["dispatch_total_entries"] = sum(d["entries"] for d in dispatch)
    report["dispatch_total_matches"] = sum(d["matches"] for d in dispatch)
    assert report["dispatch_total_entries"] == report["dispatch_total_matches"], \
        "dispatch verification total mismatch"
    assert all(d["entries"] == d["matches"] for d in dispatch), \
        "a dispatch table has mismatched entries"

    # Script pointer table and place-record usage.
    pointers = rom.u24_list(SCRIPT_TABLE, SCRIPT_COUNT)
    used = set()
    for n in range(FIRST_WORLD):
        rec = rom.bytes_at(PLACE_RECORDS + n * 14, 14)
        used.add(struct.unpack_from("<H", rec, 8)[0])
    report["script_table"] = {
        "entries": len(pointers),
        "distinct_pointers": len(set(pointers)),
        "duplicate_pointer_groups": sum(1 for p in set(pointers) if pointers.count(p) > 1),
        "max_duplicate_group": max(collections.Counter(pointers).values()),
        "used_by_place_records": len(used),
        "skipped_us_indices": sorted(SKIPPED_US),
        "skipped_in_used": sorted(used & SKIPPED_US),
    }

    # Decompression and traversal over candidate scripts only:
    # used by a place record and not in the US skip set.
    candidate = [n for n in range(SCRIPT_COUNT) if n in used and n not in SKIPPED_US]
    unpack_ok = unpack_fail = 0
    wide = narrow = boundary_differ = 0
    max_parts = 0
    sizes = []
    object_counts = []
    header_truncated = 0
    problem_kinds = collections.Counter()
    entry_past_end_distinct_positions = 0
    entries_zero = entries_total = 0
    scripts_with_duplicate_entries = 0
    agg_commands = collections.Counter()
    strict_visited = converter_visited = conservative_visited = 0
    b8_total = b8_resolved = 0
    b8_lists_seen = set()
    memory_total = memory_unclassified = 0
    memory_places_seen = set()
    show_scripts = show_single_list = show_violations = show_total = 0
    text_lists = {addr: (idx, count) for idx, (addr, count) in enumerate(TEXT_LISTS)}

    for n in candidate:
        try:
            out, stats = rom.unpack(pointers[n], max_output=0x2000)
        except RomError:
            unpack_fail += 1
            continue
        unpack_ok += 1
        sizes.append(len(out))
        object_counts.append(out[0])
        wide += 1 if stats["wide_first_boundary"] else 0
        narrow += 0 if stats["wide_first_boundary"] else 1
        boundary_differ += 1 if stats["boundary_modes_differ"] else 0
        max_parts = max(max_parts, stats["parts"])
        strict = traverse(out[1:], out[0], strict=True)
        conservative = traverse(out[1:], out[0], strict=True, stop_at_return=True)
        converter = traverse(out[1:], out[0], strict=False)
        strict_visited += len(strict["visited"])
        conservative_visited += len(conservative["visited"])
        converter_visited += len(converter["visited"])
        header_truncated += 1 if strict["header_truncated"] else 0
        for kind, _pos in strict["problems"]:
            problem_kinds[kind] += 1
        if any(k == "entry_past_end" for k, _ in strict["problems"]):
            entry_past_end_distinct_positions += 1
        entries_total += len(strict["entries"])
        entries_zero += sum(1 for e in strict["entries"] if e == 0)
        if len(strict["entries"]) != len(set(strict["entries"])):
            scripts_with_duplicate_entries += 1
        for cmd, cnt in strict["command_counts"].items():
            agg_commands[cmd] += cnt
        script = out[1:]
        lists_in_script = set()
        show_numbers = []
        for at in strict["visited"]:
            cmd = script[at]
            if cmd == 0xB8:
                addr = script[at + 1] | script[at + 2] << 8 | script[at + 3] << 16
                b8_total += 1
                lists_in_script.add(addr)
                if addr in text_lists:
                    b8_resolved += 1
                    b8_lists_seen.add(text_lists[addr][0])
            elif 0x48 <= cmd <= 0x4E:
                addr = script[at + 1] | script[at + 2] << 8 | script[at + 3] << 16
                memory_total += 1
                place = classify_memory(addr)
                if place is None:
                    memory_unclassified += 1
                else:
                    memory_places_seen.add(place)
            if cmd in (0xBB, 0xC0, 0xC1, 0xC2):
                show_numbers.append(script[at + 1])
                show_total += 1
        if show_numbers:
            show_scripts += 1
            if len(lists_in_script) == 1:
                show_single_list += 1
                _idx, count = text_lists[next(iter(lists_in_script))]
                if any(num >= count for num in show_numbers):
                    show_violations += 1

    report["candidate_scripts"] = {
        "candidate_count": len(candidate),
        "unpack_ok": unpack_ok, "unpack_fail": unpack_fail,
        "wide_first_boundary": wide, "narrow_first_boundary": narrow,
        "boundary_modes_differ": boundary_differ,
        "max_parts": max_parts,
        "unpacked_size_min": min(sizes) if sizes else None,
        "unpacked_size_max": max(sizes) if sizes else None,
        "over_0x1700": sum(1 for s in sizes if s > 0x1700),
        "object_count_max": max(object_counts) if object_counts else None,
        "object_count_min": min(object_counts) if object_counts else None,
        "header_truncated": header_truncated,
        "strict_visited_instructions": strict_visited,
        "conservative_visited_instructions": conservative_visited,
        "return_fallthrough_only_instructions": strict_visited - conservative_visited,
        "converter_style_visited_instructions": converter_visited,
        "problem_kinds": dict(sorted(problem_kinds.items())),
        "scripts_with_entry_past_end": entry_past_end_distinct_positions,
        "entries_total": entries_total,
        "entries_zero": entries_zero,
        "scripts_with_duplicate_entries": scripts_with_duplicate_entries,
        "distinct_commands_seen": len(agg_commands),
        "total_visited_instructions": sum(agg_commands.values()),
        "never_seen_implemented": [
            f"{c:02X}" for c in range(256)
            if f"{c:02X}" not in agg_commands and c not in UNUSED_COMMANDS
        ],
        "unused_commands_seen": [
            f"{c:02X}" for c in sorted(UNUSED_COMMANDS) if f"{c:02X}" in agg_commands
        ],
        "b8_total": b8_total, "b8_resolved": b8_resolved,
        "b8_distinct_lists_seen": len(b8_lists_seen),
        "memory_total": memory_total,
        "memory_unclassified": memory_unclassified,
        "memory_places_seen": len(memory_places_seen),
        "show_scripts": show_scripts,
        "show_single_list_scripts": show_single_list,
        "show_violations_single_list": show_violations,
        "show_total": show_total,
    }

    # Dialogue list structure (US only).
    list_report = []
    for idx, (addr, count) in enumerate(TEXT_LISTS):
        bank = addr & 0xFF0000
        ptrs = rom.u16_list(addr, count)
        terminated = 0
        lengths = []
        for p in ptrs:
            at = bank | p
            steps = 0
            while steps <= 10000 and at < bank + 0x10000:
                code = rom.u8(at)
                at += 2 if code in (1, 2, 3, 0x12) else 1
                steps += 1
                if code == 0:
                    terminated += 1
                    lengths.append(at - (bank | p))
                    break
        list_report.append({
            "index": idx, "address": f"{addr:06X}", "count": count,
            "pointers_monotonic": all(ptrs[i] <= ptrs[i + 1] for i in range(len(ptrs) - 1)),
            "distinct_pointers": len(set(ptrs)),
            "terminated": terminated,
            "length_min": min(lengths) if lengths else None,
            "length_max": max(lengths) if lengths else None,
        })
    report["dialogue_lists"] = list_report
    report["dialogue_lists_total_entries"] = sum(d["count"] for d in list_report)
    report["dialogue_lists_all_terminated"] = all(d["terminated"] == d["count"] for d in list_report)

    text = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.out:
        with open(args.out, "w", encoding="utf-8") as fh:
            fh.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
