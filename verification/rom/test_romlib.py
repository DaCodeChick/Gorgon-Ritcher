#!/usr/bin/env python3
"""Synthetic tests for romlib.  Run before trusting shipped-data results.

    python3 -m unittest discover -s verification/rom -p 'test_*.py'

No ROM file is read by these tests: unpack/traversal are exercised on
hand-built synthetic blocks and scripts.
"""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from romlib import (Rom, RomError, UnknownCommand, command_length,  # noqa: E402
                    parse_asm_symbols, parse_dispatch_table,
                    traverse, verify_dispatch_table)


def fake_rom(data):
    rom = Rom.__new__(Rom)
    rom.data = bytes(data)
    rom.path = "<synthetic>"
    return rom


def build_two_part_block(first_items, second_items, *, wide, next_group_count):
    """Build a two-part block: part 1 has exactly 8 items (the decoder's
    initial group size), part 2 has ``next_group_count`` items, then a
    terminating zero-item boundary.

    ``first_items`` / ``second_items`` are lists of ('lit', byte) or
    ('copy', distance, length) with length >= 3.
    """
    assert len(first_items) == 8
    assert len(second_items) == next_group_count
    shift = 11 if wide else 12
    mask = 0x7FF if wide else 0x0FFF

    def encode(items):
        flags = 0
        payload = bytearray()
        for bit, item in enumerate(items):
            if item[0] == "lit":
                payload.append(item[1])
            else:
                flags |= 1 << bit
                _, distance, length = item
                assert 0 <= distance <= mask
                assert length >= 3
                payload += struct.pack("<H", distance | ((length - 3) << shift))
        return bytes([flags]) + bytes(payload)

    part1 = encode(first_items)
    part2 = encode(second_items)
    first_end = 2 + len(part1)
    boundary1 = (0xC0 if wide else 0x00) | next_group_count
    second_end = first_end + 3 + len(part2)
    return (struct.pack("<H", first_end - 2) + part1 + bytes([boundary1])
            + struct.pack("<H", second_end) + part2 + b"\x00")


class UnpackTests(unittest.TestCase):
    def test_narrow_mode_with_copy(self):
        block = build_two_part_block(
            [("lit", c) for c in b"ABCDEFGH"],
            [("lit", ord("I")), ("copy", 8, 3)],
            wide=False, next_group_count=2)
        out, stats = fake_rom(block).unpack(0xC00000)
        self.assertEqual(out, b"ABCDEFGHIBCD")
        self.assertFalse(stats["wide_first_boundary"])
        self.assertEqual(stats["parts"], 2)
        self.assertFalse(stats["boundary_modes_differ"])

    def test_wide_mode_with_overlapping_copy(self):
        block = build_two_part_block(
            [("lit", ord("A"))] * 8,
            [("lit", ord("B")), ("copy", 1, 5)],
            wide=True, next_group_count=2)
        out, stats = fake_rom(block).unpack(0xC00000)
        self.assertEqual(out, b"AAAAAAAA" + b"BBBBBB")
        self.assertTrue(stats["wide_first_boundary"])

    def test_copy_beyond_output_is_rejected(self):
        block = build_two_part_block(
            [("lit", ord("A"))] * 8,
            [("copy", 9, 3), ("lit", ord("B"))],
            wide=False, next_group_count=2)
        with self.assertRaises(RomError):
            fake_rom(block).unpack(0xC00000)

    def test_zero_distance_is_rejected(self):
        block = build_two_part_block(
            [("lit", ord("A"))] * 8,
            [("copy", 0, 3), ("lit", ord("B"))],
            wide=False, next_group_count=2)
        with self.assertRaises(RomError):
            fake_rom(block).unpack(0xC00000)

    def test_truncated_block_is_rejected(self):
        block = build_two_part_block(
            [("lit", ord("A"))] * 8,
            [("lit", ord("B")), ("copy", 1, 3)],
            wide=False, next_group_count=2)
        with self.assertRaises(RomError):
            fake_rom(block[:-3]).unpack(0xC00000)


class AddressTests(unittest.TestCase):
    def test_canonical_offset(self):
        rom = fake_rom(bytes(0x10000))
        self.assertEqual(rom.offset(0xC00000), 0)
        self.assertEqual(rom.offset(0xC0FFC0), 0xFFC0)

    def test_bank_below_c0_rejected(self):
        rom = fake_rom(bytes(0x10000))
        with self.assertRaises(RomError):
            rom.offset(0xBFFFFF)

    def test_past_image_rejected(self):
        rom = fake_rom(bytes(16))
        with self.assertRaises(RomError):
            rom.bytes_at(0xC00010, 1)


class LengthTests(unittest.TestCase):
    def test_fixed_and_variable_lengths(self):
        self.assertEqual(command_length(bytes([0x00]), 0), 1)
        self.assertEqual(command_length(bytes([0xB8, 0, 0, 0]), 0), 4)
        # COPY: 4 + u16 length field at +4 (9 bytes total, payload included)
        self.assertEqual(command_length(bytes([0x4E, 0, 0, 0x7E, 5, 0, 1, 2, 3]), 0), 9)
        # 0x2E kind 4 -> 6; kind 8 -> 3 + u16 at +3
        self.assertEqual(command_length(bytes([0x2E, 0x40, 0, 0, 0, 0]), 0), 6)
        self.assertEqual(command_length(bytes([0x2E, 0x80, 0, 3, 0, 0]), 0), 6)
        # 0x88 kind 2 -> 4; kind 8 -> 2 + u16 at +2
        self.assertEqual(command_length(bytes([0x88, 0x20, 0, 0]), 0), 4)
        self.assertEqual(command_length(bytes([0x88, 0x80, 4, 0, 0, 0]), 0), 6)
        # 0xF1 / 0xFF
        self.assertEqual(command_length(bytes([0xF1, 0]), 0), 2)
        self.assertEqual(command_length(bytes([0xF1, 1, 0]), 0), 3)
        self.assertEqual(command_length(bytes([0xFF, 0x90, 0, 0, 0]), 0), 5)
        self.assertEqual(command_length(bytes([0xFF, 0x80]), 0), 2)

    def test_unused_command_has_no_length(self):
        with self.assertRaises(UnknownCommand):
            command_length(bytes([0x01]), 0)

    def test_truncated_variable_command_rejected(self):
        with self.assertRaises(RomError):
            command_length(bytes([0x4E, 0]), 0)


def make_script(code, *, objects=1, entry=32):
    header = struct.pack(f"<{objects * 16}H", *([entry] * (objects * 16)))
    pad = bytes(max(0, entry - len(header)))
    return header + pad + bytes(code)


class VariableLengthBoundsTests(unittest.TestCase):
    def test_2e_kind8_truncated_length_field(self):
        # kind 8, only 4 bytes present: u16 at +3 cannot be read.
        with self.assertRaises(RomError):
            command_length(bytes([0x2E, 0x80, 0, 1]), 0)

    def test_88_kind8_truncated_length_field(self):
        # kind 8, only 3 bytes present: u16 at +2 cannot be read.
        with self.assertRaises(RomError):
            command_length(bytes([0x88, 0x80, 1]), 0)

    def test_2e_kind8_length_below_field_size(self):
        # u16 = 0 gives length 3, shorter than the 5-byte header.
        with self.assertRaises(RomError):
            command_length(bytes([0x2E, 0x80, 0, 0, 0]), 0)

    def test_88_kind8_length_below_field_size(self):
        with self.assertRaises(RomError):
            command_length(bytes([0x88, 0x80, 0, 0]), 0)

    def test_4e_length_below_field_size(self):
        with self.assertRaises(RomError):
            command_length(bytes([0x4E, 0, 0, 0x7E, 0, 0]), 0)

    def test_2e_kind8_minimum_valid_length(self):
        self.assertEqual(command_length(bytes([0x2E, 0x80, 0, 2, 0]), 0), 5)

    def test_88_kind8_minimum_valid_length(self):
        self.assertEqual(command_length(bytes([0x88, 0x80, 2, 0]), 0), 4)


class TraverseTests(unittest.TestCase):
    def test_unconditional_forward_jump_skips_bytes(self):
        # 0x10, distance 2 from operand byte (33) -> 35; 35 is $00.
        rep = traverse(make_script([0x10, 2, 0xFF, 0xFF, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 35])

    def test_conditional_jump_explores_both_outcomes(self):
        # 0x12 len 5, distance byte at 36, value 2 -> target 38.
        rep = traverse(make_script([0x12, 0, 0, 0, 2, 0x00, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 37, 38])

    def test_cycle_terminates(self):
        # 0x11, distance 1 from operand byte (33) -> 32.
        rep = traverse(make_script([0x11, 1]), 1)
        self.assertEqual(rep["visited"], [32])

    def test_unknown_command_recorded_not_guessed(self):
        rep = traverse(make_script([0x01]), 1)
        self.assertEqual(rep["visited"], [])
        self.assertEqual(rep["problems"], [("unknown_command", 32)])

    def test_entry_past_end_recorded(self):
        # Header only: every entry points at 999, past the 32-byte script.
        script = struct.pack("<16H", *([999] * 16))
        rep = traverse(script, 1)
        self.assertEqual(rep["problems"], [("entry_past_end", 999)])

    def test_ff_scene_subcommand_strict_stop(self):
        rep = traverse(make_script([0xFF, 0x80, 0x00]), 1, strict=True)
        self.assertEqual(rep["visited"], [32])
        rep = traverse(make_script([0xFF, 0x80, 0x00]), 1, strict=False)
        self.assertEqual(rep["visited"], [32, 34])

    def test_conditional_jump_past_end_recorded_not_skipped(self):
        # 0x12 len 5, distance byte at 36, value 200 -> target 236, past
        # the 39-byte script.  Fall-through (37, 38) must still be
        # visited, and the bad target must be recorded, not dropped.
        rep = traverse(make_script([0x12, 0, 0, 0, 200, 0x00, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 37, 38])
        # The bad jump target is recorded; the trailing $00's
        # fall-through past the block end is the normal terminal
        # signature of a block ending in a return.
        self.assertEqual(rep["problems"],
                         [("fallthrough_past_end", 39),
                          ("jump_target_past_end", 236)])

    def test_stay_here_does_not_fall_through(self):
        # $B2 returns its own position forever; the byte after it
        # is not a fall-through boundary.
        rep = traverse(make_script([0xB2, 0x00]), 1)
        self.assertEqual(rep["visited"], [32])
        self.assertEqual(rep["problems"], [])

    def test_press_condition_uses_distance_byte_at_offset_1(self):
        # 0x3B len 2, distance byte at 33, value 2 -> target 35.
        rep = traverse(make_script([0x3B, 2, 0x00, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 34, 35])

    def test_duplicate_entries_collapse_to_one_visit(self):
        # make_script fills all 16 entries with the same value.
        rep = traverse(make_script([0xB0, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 33])
        self.assertEqual(rep["command_counts"], {"B0": 1, "00": 1})

    def test_entry_into_header_rejected(self):
        # Entry 0 points into the 32-byte function-pointer table.
        script = struct.pack("<16H", *([0] * 16)) + bytes([0xB0, 0x00])
        rep = traverse(script, 1)
        self.assertEqual(rep["visited"], [])
        self.assertEqual(rep["problems"], [("entry_into_header", 0)])

    def test_jump_into_header_rejected(self):
        # $11 at 32, distance 32 -> target 1, inside the header.
        rep = traverse(make_script([0x11, 32]), 1)
        self.assertEqual(rep["problems"], [("target_into_header", 1)])

    def test_overlapping_boundary_is_decoded(self):
        # $77 at 32 (len 2, operand 0x17); $11 at 34 jumps back to
        # 33, the operand byte, which decodes as $17 itself.
        rep = traverse(make_script([0x77, 0x17, 0x11, 2]), 1)
        self.assertEqual(rep["visited"], [32, 33, 34])

    def test_stop_at_return_is_conservative(self):
        rep = traverse(make_script([0x00, 0xB0, 0x00]), 1, stop_at_return=True)
        self.assertEqual(rep["visited"], [32])
        rep = traverse(make_script([0x00, 0xB0, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 33, 34])

    def test_return_byte_is_a_resumption_boundary(self):
        # $00 is one byte; the byte after it is visited by fall-through.
        rep = traverse(make_script([0x00, 0xB0, 0x00]), 1)
        self.assertEqual(rep["visited"], [32, 33, 34])


class DispatchParseTests(unittest.TestCase):
    def test_parse_and_verify_against_synthetic_asm(self):
        with tempfile.TemporaryDirectory() as td:
            asm_dir = os.path.join(td, "asm", "ct", "field")
            os.makedirs(asm_dir)
            with open(os.path.join(asm_dir, "x.asm"), "w") as fh:
                fh.write("    %at($C01000, $C01000)\n"
                         "HandlerA:\n    rts\n"
                         "    %at($C01002, $C01002)\n"
                         "HandlerB:\n    rts\n"
                         "    %at($C02000, $C02000)\n"
                         "MyTable:\n"
                         "    dw lo16(HandlerA)\n"
                         "    dw lo16(HandlerB)\n"
                         "    dw lo16(HandlerA)\n")
            symbols = parse_asm_symbols(td)
            self.assertEqual(symbols["HandlerA"], 0xC01000)
            names = parse_dispatch_table(td, "asm/ct/field/x.asm", "MyTable")
            self.assertEqual(names, ["HandlerA", "HandlerB", "HandlerA"])
            data = bytearray(0x3000)
            data[0x2000:0x2006] = struct.pack("<3H", 0x1000, 0x1002, 0x1000)
            rep = verify_dispatch_table(fake_rom(data), 0xC02000, names, symbols)
            self.assertEqual(rep["matches"], 3)
            self.assertEqual(rep["next_address"], 0xC02006)


if __name__ == "__main__":
    unittest.main()
