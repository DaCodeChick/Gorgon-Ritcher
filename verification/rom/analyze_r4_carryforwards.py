#!/usr/bin/env python3
"""Aggregate-only R4 carry-forward measurement harness (US ROM, read-only).

Measures statically recoverable counts behind the R4 carry-forward review:

* field-event script instructions that touch the memory-operand commands
  ($48-$4E), inter-object calls ($02-$07), scene handover ($FF), enemy
  loading ($83), battle trigger ($D8), and object animation commands;
* the reachable object slots, function-level nibbles and aggregate counts
  associated with those commands;
* the US save-block range list at $FF:FA7B (ROM static content) and which
  state-CSV rows / RNG rows fall inside it;
* alias statistics over config/ct/ram/*.csv and the script-specified
  memory whitelist.

Usage:
    python3 verification/rom/analyze_r4_carryforwards.py \
        --rom "/path/to/Chrono Trigger (USA).sfc" \
        --corpus /path/to/chronotrigger [--out report.json]

The ROM is opened read-only and identified by SHA-1.  Output is
deterministic aggregate statistics only: no script bytes, dialogue text,
raw dispatch tables, save payload bytes or other extracted game content
are printed or written.  This is E4 ROM-content evidence plus S1/S2
source-derived semantics; it is not execution evidence.
"""
from __future__ import annotations

import argparse
import collections
import csv
import glob
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from romlib import Rom, RomError, parse_asm_symbols, parse_dispatch_table, traverse

EXPECTED_SHA1 = "de5822f4f2f7a55acb8926d4c0eaa63d5d989312"
SCRIPT_TABLE = 0xFCF9F0
SCRIPT_COUNT = 513
FIRST_WORLD = 496
PLACE_RECORDS = 0xF60000
SKIPPED_US = set(range(231, 236)) | {320, 321, 322}

# Converter-side memory classification ranges (first, count), from
# CT@21d4d3d:native/ct/tools/convert/field_scripts.py MEMORY_PLACES.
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

CALL_COMMANDS = (0x02, 0x03, 0x04, 0x05, 0x06, 0x07)
ANIMATION_COMMANDS = (0xAA, 0xAB, 0xAC, 0xAE, 0xB3, 0xB4, 0xB7)
MEMORY_COMMANDS = tuple(range(0x48, 0x4F))
SAVE_LIST_TABLE = 0xFFFA7B
SAVE_LIST_ENTRIES = 8


def normalize_memory(address: int) -> int:
    """Apply the SNES low-bank WRAM mirror rule (banks 00-3F, <$2000)."""
    if (address & 0xFFFF) < 0x2000 and (address >> 16) < 0x40:
        return 0x7E0000 | (address & 0xFFFF)
    return address


def classify_memory(address: int):
    normalized = normalize_memory(address)
    for idx, (first, count) in enumerate(MEMORY_PLACES):
        base = normalize_memory(first)
        if base <= normalized < base + count:
            return idx
    return None


def load_ram_csv(corpus: str):
    areas = {}
    rows_total = 0
    declared = 0
    for path in sorted(glob.glob(os.path.join(corpus, "config", "ct", "ram", "*.csv"))):
        area = os.path.basename(path)[:-4]
        rows = []
        with open(path, newline="", encoding="utf-8") as fh:
            for row in csv.DictReader(fh):
                raw = row["us"]
                if raw.startswith("JP:"):
                    raw = raw[3:]
                address = int(raw, 16)
                size = int(row["type"][1:]) // 8
                count = int(row["count"])
                rows.append((address, size, count, row["name"], row["meaning"]))
                rows_total += 1
                declared += size * count
        areas[area] = rows
    return areas, rows_total, declared


def alias_summary(areas, include_jp: bool, byte_width: bool = True):
    owners = collections.defaultdict(set)
    for area, rows in areas.items():
        if not include_jp and area == "jp":
            continue
        for address, size, count, _name, _meaning in rows:
            span = size * count if byte_width else count
            for i in range(span):
                owners[address + i].add(area)
    aliased = sum(1 for value in owners.values() if len(value) > 1)
    return {"areas": sum(1 for area in areas if include_jp or area != "jp"),
            "unique_bytes": len(owners), "aliased_bytes": aliased}


def read_save_ranges(rom: Rom):
    entries = []
    saved = set()
    for index in range(SAVE_LIST_ENTRIES):
        offset = index * 5
        address = rom.u8(SAVE_LIST_TABLE + offset) | (rom.u8(SAVE_LIST_TABLE + offset + 1) << 8)
        bank = rom.u8(SAVE_LIST_TABLE + offset + 2)
        length = rom.u8(SAVE_LIST_TABLE + offset + 3) | (rom.u8(SAVE_LIST_TABLE + offset + 4) << 8)
        base = normalize_memory((bank << 16) | address)
        entries.append({"bank": bank, "address": address, "length": length,
                        "base": base, "end": base + length - 1})
        for i in range(length):
            saved.add(base + i)
    return entries, saved


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", required=True)
    ap.add_argument("--corpus", required=True)
    ap.add_argument("--out", default=None)
    args = ap.parse_args(argv)

    rom = Rom(args.rom)
    if rom.sha1 != EXPECTED_SHA1:
        raise SystemExit(f"unexpected ROM SHA-1: {rom.sha1}")

    report = {
        "rom": {"sha1": rom.sha1, "size": len(rom.data)},
    }

    # ---- state CSV ownership and save-block ranges ----
    areas, rows_total, declared = load_ram_csv(args.corpus)
    owners = collections.defaultdict(set)
    row_at = collections.defaultdict(list)
    for area, rows in areas.items():
        for address, size, count, name, meaning in rows:
            for i in range(size * count):
                owners[address + i].add(area)
                row_at[address + i].append((area, name))
    alias_bytes = {address: claimed for address, claimed in owners.items() if len(claimed) > 1}
    pair_counts = collections.Counter()
    for claimed in alias_bytes.values():
        pair_counts["+".join(sorted(claimed))] += 1
    moment_fields = 0
    moment_bytes = 0
    moment_by_area = collections.Counter()
    for area, rows in areas.items():
        for _address, size, count, _name, meaning in rows:
            if "for the moment" in meaning:
                moment_fields += 1
                moment_bytes += size * count
                moment_by_area[area] += 1

    entries, saved = read_save_ranges(rom)
    saved_rows = []
    seen = set()
    for address in sorted(saved):
        for area, name in row_at.get(address, []):
            if (area, name) not in seen:
                seen.add((area, name))
                saved_rows.append({"area": area, "address": f"{address:06X}", "name": name})

    rng_rows = []
    for area, rows in areas.items():
        for address, size, count, name, meaning in rows:
            text = (name + " " + meaning).lower()
            if any(key in text for key in ("random", "draw", "seed")):
                rng_rows.append({
                    "area": area, "address": f"{address:06X}", "name": name,
                    "bytes": size * count,
                    "saved_bytes": sum(1 for i in range(size * count)
                                       if address + i in saved),
                })

    report["state_ownership"] = {
        "area_rows": {area: len(rows) for area, rows in sorted(areas.items())},
        "rows": rows_total,
        "declared_bytes_byte_width": declared,
        "unique_bytes_byte_width": len(owners),
        "aliased_bytes_byte_width": len(alias_bytes),
        "top_alias_groups_byte_width": pair_counts.most_common(12),
        "r1_metric_count_only_no_jp": alias_summary(areas, include_jp=False, byte_width=False),
        "byte_width_no_jp": alias_summary(areas, include_jp=False, byte_width=True),
        "for_the_moment": {"fields": moment_fields, "bytes": moment_bytes,
                           "fields_by_area": dict(sorted(moment_by_area.items()))},
        "save_list": {
            "entries": [{"base": f"{e['base']:06X}", "end": f"{e['end']:06X}",
                         "length": e["length"]} for e in entries],
            "unique_bytes": len(saved),
            "aliased_bytes_inside": sum(1 for address in saved if len(owners.get(address, ())) > 1),
            "rows_inside": saved_rows,
        },
        "rng_rows": rng_rows,
        "rng_rows_saved": [r for r in rng_rows if r["saved_bytes"]],
    }

    # ---- script traversal and command aggregates ----
    names = parse_dispatch_table(args.corpus, "asm/ct/field/event_start.asm", "EventCommand")
    pointers = rom.u24_list(SCRIPT_TABLE, SCRIPT_COUNT)
    place_script_counts = collections.Counter()
    for n in range(FIRST_WORLD):
        rec = rom.bytes_at(PLACE_RECORDS + n * 14, 14)
        place_script_counts[struct.unpack_from("<H", rec, 8)[0]] += 1
    candidate = [n for n in range(SCRIPT_COUNT)
                 if place_script_counts[n] > 0 and n not in SKIPPED_US]

    counters = collections.Counter()
    commands = collections.Counter()
    memory_cmd = collections.Counter()
    memory_place = collections.Counter()
    memory_place_cmd = collections.defaultdict(collections.Counter)
    memory_addresses = collections.Counter()
    memory_unclassified = 0
    copy_lengths = []
    call_cmd = collections.Counter()
    call_objects = collections.Counter()
    call_levels = collections.Counter()
    member_operands = collections.defaultdict(collections.Counter)
    scene_values = collections.Counter()
    scene_scripts = collections.defaultdict(set)
    battle_pairs = collections.Counter()
    battle_scripts = set()
    battle_setup_bits = collections.Counter()
    battle_option_bits = collections.Counter()
    enemy_ops = []
    enemy_scripts = set()
    enemy_kinds = collections.Counter()
    enemy_slots = collections.Counter()
    animation = collections.defaultdict(collections.Counter)

    for script_number in candidate:
        try:
            raw, _ = rom.unpack(pointers[script_number], max_output=0x2000)
        except RomError:
            continue
        script = raw[1:]
        traversed = traverse(script, raw[0], strict=True)
        counters["scripts"] += 1
        counters["visited"] += len(traversed["visited"])
        for at in traversed["visited"]:
            cmd = script[at]
            commands[cmd] += 1
            if cmd in MEMORY_COMMANDS:
                address = script[at + 1] | (script[at + 2] << 8) | (script[at + 3] << 16)
                place = classify_memory(address)
                memory_cmd[cmd] += 1
                if place is None:
                    memory_unclassified += 1
                else:
                    memory_place[place] += 1
                    memory_place_cmd[place][cmd] += 1
                memory_addresses[normalize_memory(address)] += 1
                if cmd == 0x4E and at + 5 < len(script):
                    length = script[at + 4] | (script[at + 5] << 8)
                    copy_lengths.append(max(0, length - 2))
            elif cmd in CALL_COMMANDS:
                call_cmd[cmd] += 1
                if cmd >= 0x05:
                    member_operands[cmd][script[at + 1]] += 1
                else:
                    call_objects[script[at + 1]] += 1
                call_levels[(script[at + 2] >> 4) & 0x0F] += 1
            elif cmd == 0xFF and at + 1 < len(script):
                value = script[at + 1]
                scene_values[value] += 1
                if value < 0x80:
                    scene_scripts[value & 0x1F].add(script_number)
            elif cmd == 0xD8 and at + 2 < len(script):
                battle_pairs[(script[at + 1], script[at + 2])] += 1
                battle_scripts.add(script_number)
                for bit in range(8):
                    if script[at + 1] & (1 << bit):
                        battle_setup_bits[bit] += 1
                    if script[at + 2] & (1 << bit):
                        battle_option_bits[bit] += 1
            elif cmd == 0x83 and at + 2 < len(script):
                enemy_ops.append((script[at + 1], script[at + 2]))
                enemy_scripts.add(script_number)
                enemy_kinds[script[at + 1]] += 1
                enemy_slots[script[at + 2]] += 1
            elif cmd in ANIMATION_COMMANDS and at + 1 < len(script):
                animation[cmd][script[at + 1]] += 1
                if cmd == 0xB7 and at + 2 < len(script):
                    animation["B7_times"][script[at + 2]] += 1

    place_detail = []
    for idx, count in sorted(memory_place.items()):
        first, size = MEMORY_PLACES[idx]
        base = normalize_memory(first)
        names_seen = []
        seen_local = set()
        for i in range(size):
            for area, name in row_at.get(base + i, []):
                if (area, name) not in seen_local:
                    seen_local.add((area, name))
                    names_seen.append(f"{area}:{name}")
        place_detail.append({
            "first": f"{first:06X}", "base": f"{base:06X}", "bytes": size,
            "count": count,
            "commands": {f"{k:02X}": v for k, v in sorted(memory_place_cmd[idx].items())},
            "saved_bytes": sum(1 for i in range(size) if base + i in saved),
            "aliased_bytes": sum(1 for i in range(size) if len(owners.get(base + i, ())) > 1),
            "rows": names_seen[:8],
        })
    touched = set()
    for idx in memory_place:
        first, size = MEMORY_PLACES[idx]
        base = normalize_memory(first)
        for i in range(size):
            touched.add(base + i)

    scene_map = {}
    for value, count in sorted(scene_values.items()):
        if value >= 0x80:
            continue
        scene = value & 0x1F
        entry = scene_map.setdefault(scene, {"commands": 0, "scripts": 0, "places": 0,
                                              "no_music_commands": 0, "bit6_commands": 0})
        entry["commands"] += count
        if value & 0x20:
            entry["no_music_commands"] += count
        if value & 0x40:
            entry["bit6_commands"] += count
    for scene, scripts in scene_scripts.items():
        if scene in scene_map:
            scene_map[scene]["scripts"] = len(scripts)
            scene_map[scene]["places"] = sum(place_script_counts[n] for n in scripts)

    report["field_script_aggregates"] = {
        "candidate_scripts": counters["scripts"],
        "strict_visited_instructions": counters["visited"],
        "commands": {
            f"{c:02X}": {"name": names[c], "count": commands[c]}
            for c in sorted(set(MEMORY_COMMANDS) | set(CALL_COMMANDS) |
                            {0x83, 0xD8, 0xFF} | set(ANIMATION_COMMANDS))
        },
        "memory_operands": {
            "total": sum(memory_cmd.values()),
            "unclassified": memory_unclassified,
            "by_command": {f"{k:02X}": v for k, v in sorted(memory_cmd.items())},
            "distinct_normalized_addresses": len(memory_addresses),
            "places_touched": len(memory_place),
            "place_bytes": len(touched),
            "place_bytes_with_ram_row": sum(1 for a in touched if a in row_at),
            "place_bytes_saved": sum(1 for a in touched if a in saved),
            "place_bytes_aliased": sum(1 for a in touched if len(owners.get(a, ())) > 1),
            "copy_blocks": {
                "count": len(copy_lengths),
                "bytes_total": sum(copy_lengths),
                "bytes_min": min(copy_lengths) if copy_lengths else None,
                "bytes_max": max(copy_lengths) if copy_lengths else None,
            },
            "place_detail": place_detail,
        },
        "calls": {
            "by_command": {f"{k:02X}": v for k, v in sorted(call_cmd.items())},
            "distinct_object_operands_02_04": len(call_objects),
            "object_operands_02_04_top": call_objects.most_common(12),
            "level_histogram": {str(k): v for k, v in sorted(call_levels.items())},
            "member_operands_05_07": {
                f"{cmd:02X}": {str(op): count for op, count in sorted(values.items())}
                for cmd, values in sorted(member_operands.items())
            },
        },
        "scenes": {
            "field_scene_commands": sum(v for k, v in scene_values.items() if k < 0x80),
            "tunnel_commands_80_83": {f"{k:02X}": v for k, v in sorted(scene_values.items())
                                       if 0x80 <= k < 0x84},
            "subcommands_90_plus": {
                "distinct": len([k for k in scene_values if k >= 0x90]),
                "total": sum(v for k, v in scene_values.items() if k >= 0x90),
            },
            "scene_by_masked_number": {str(k): v for k, v in sorted(scene_map.items())},
        },
        "battle": {
            "trigger_d8_count": sum(battle_pairs.values()),
            "trigger_script_count": len(battle_scripts),
            "trigger_place_count": sum(place_script_counts[n] for n in battle_scripts),
            "distinct_setup_option_pairs": len(battle_pairs),
            "top_setup_option_pairs": [
                {"setup": f"{a:02X}", "options": f"{b:02X}", "count": c}
                for (a, b), c in battle_pairs.most_common(12)],
            "setup_bit_counts": {str(k): v for k, v in sorted(battle_setup_bits.items())},
            "option_bit_counts": {str(k): v for k, v in sorted(battle_option_bits.items())},
            "load_enemy_83_count": len(enemy_ops),
            "load_enemy_script_count": len(enemy_scripts),
            "load_enemy_place_count": sum(place_script_counts[n] for n in enemy_scripts),
            "load_enemy_distinct_operand_pairs": len(set(enemy_ops)),
            "load_enemy_distinct_kind_operands": len(enemy_kinds),
            "load_enemy_kind_min": min(enemy_kinds) if enemy_kinds else None,
            "load_enemy_kind_max": max(enemy_kinds) if enemy_kinds else None,
            "load_enemy_slot_operands": {f"{k:02X}": v for k, v in sorted(enemy_slots.items())},
        },
        "animation": {
            (f"{k:02X}" if isinstance(k, int) else k): {
                "name": names[k] if isinstance(k, int) else k,
                "count": sum(v.values()),
                "distinct_operands": len(v),
                "top_operands": v.most_common(6),
            }
            for k, v in sorted(animation.items(), key=lambda item: str(item[0]))
        },
    }

    text = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.out:
        with open(args.out, "w", encoding="utf-8") as fh:
            fh.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
