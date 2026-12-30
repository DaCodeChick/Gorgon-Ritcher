#!/usr/bin/env python3
"""Read-only, bounded research readers for the pinned US Chrono Trigger ROM.

Independently authored research-support code.  It is not the upstream
converter, it does not execute any corpus code, and it never writes to the
ROM.  The decompression and script-length specifications implemented here
were derived from the R3 research record (PKG-CFMT, R3-content-formats
section 7) and cross-checked against handler behaviour in the certified C
reconstruction; no corpus implementation was transcribed.

Evidence scope: results from this module are E4 ROM-content evidence about
*data*.  They are not runtime (S4) evidence about the original game.

All public operations are checked: canonical HiROM addresses outside
0xC00000..0xC00000+len(rom) raise RomError, decompression and traversal are
bounded, and malformed or unknown input is reported, never guessed at.
"""
from __future__ import annotations

import hashlib
import os
import re
import struct

EXPECTED_SHA1 = "de5822f4f2f7a55acb8926d4c0eaa63d5d989312"
BASE = 0xC00000


class RomError(ValueError):
    """Malformed, out-of-bounds, or otherwise unsupported input."""


class UnknownCommand(RomError):
    """A field-event command byte with no defined length.

    Raised instead of guessing a length, so traversal stops on that path
    and the caller records the occurrence explicitly.
    """


# ---------------------------------------------------------------------------
# ROM access
# ---------------------------------------------------------------------------

class Rom:
    def __init__(self, path, *, expected_sha1=EXPECTED_SHA1):
        # Open read-only and never retain a writable handle.
        with open(path, "rb") as fh:
            self.data = fh.read()
        self.path = os.path.abspath(path)
        if expected_sha1 is not None:
            digest = hashlib.sha1(self.data).hexdigest()
            if digest != expected_sha1:
                raise RomError(f"SHA-1 mismatch: got {digest}, expected {expected_sha1}")
        if len(self.data) == 0:
            raise RomError("empty ROM image")

    @property
    def sha1(self):
        return hashlib.sha1(self.data).hexdigest()

    def offset(self, address):
        """Canonical HiROM address -> file offset.

        Only bank 0xC0..0xFF addresses are canonical here.  Mirrored
        addresses and bank-relative low halves are *not* accepted: callers
        must supply the full address, and this is checked, not assumed.
        """
        if not isinstance(address, int) or isinstance(address, bool):
            raise RomError(f"address is not an int: {address!r}")
        if not (0xC0 <= (address >> 16) & 0xFF <= 0xFF):
            raise RomError(f"address outside banks C0-FF: {address:#x}")
        off = address - BASE
        if off < 0 or off >= len(self.data):
            raise RomError(f"address outside image: {address:#x}")
        return off

    def bytes_at(self, address, size):
        if not isinstance(size, int) or size < 0:
            raise RomError(f"bad size {size!r}")
        off = self.offset(address)
        if off + size > len(self.data):
            raise RomError(f"read of {size} bytes at {address:#x} runs past image")
        return self.data[off:off + size]

    def u8(self, address):
        return self.bytes_at(address, 1)[0]

    def u16(self, address):
        return struct.unpack("<H", self.bytes_at(address, 2))[0]

    def u16_list(self, address, count):
        if count < 0:
            raise RomError("negative count")
        raw = self.bytes_at(address, 2 * count)
        return list(struct.unpack(f"<{count}H", raw)) if count else []

    def u24_list(self, address, count):
        if count < 0:
            raise RomError("negative count")
        raw = self.bytes_at(address, 3 * count)
        return [raw[i] | raw[i + 1] << 8 | raw[i + 2] << 16
                for i in range(0, len(raw), 3)]

    # -- header ---------------------------------------------------------
    def header(self):
        """Parse the internal header at file offset 0xFFC0 (address 0xC0FFC0).

        Field layout (SNES header): 21-byte title, then map mode, chip
        type, ROM size, RAM size, country, developer ID, version,
        checksum complement (LE), checksum (LE).  The version is the
        byte at 0xFFDB; it is not a character of the title string.
        """
        raw = self.bytes_at(0xC0FFC0, 0x20)
        return {
            "title": raw[0:21].decode("ascii", errors="replace"),
            "map_mode": raw[0x15],
            "chip_type": raw[0x16],
            "rom_size_code": raw[0x17],
            "ram_size_code": raw[0x18],
            "country": raw[0x19],
            "developer_id": raw[0x1A],
            "version": raw[0x1B],
            "checksum_complement": struct.unpack_from("<H", raw, 0x1C)[0],
            "checksum": struct.unpack_from("<H", raw, 0x1E)[0],
            "expanded_header": self.data[0xFFB0:0xFFC0].decode("ascii", errors="replace"),
        }

    def validate_checksum(self):
        """Independently compute the SNES checksum and compare.

        The stored complement/checksum pair is first normalised to
        0x0000 / 0xFFFF (any value plus its complement contributes the
        same amount modulo 2**16, so the result is independent of the
        stored pair), then every byte of the image is summed modulo
        2**16.  This is strictly stronger than checking that the two
        stored words sum to 0xFFFF.
        """
        h = self.header()
        norm = bytearray(self.data)
        norm[0xFFDC:0xFFDE] = b"\x00\x00"
        norm[0xFFDE:0xFFE0] = b"\xff\xff"
        computed = sum(norm) & 0xFFFF
        return {
            "computed": computed,
            "stored_checksum": h["checksum"],
            "stored_complement": h["checksum_complement"],
            "checksum_matches": computed == h["checksum"],
            "complement_is_inverse": (h["checksum"] ^ 0xFFFF) == h["checksum_complement"],
        }

    # -- decompression --------------------------------------------------
    def unpack(self, address, *, max_output=16 * 1024 * 1024, max_parts=100000):
        """Decompress one packed block at a canonical address.

        Returns (bytes, stats).  Raises RomError on any structural
        problem: part boundaries not strictly increasing, reads past the
        image, a back-reference distance of 0 or beyond the output
        produced so far, an output limit, or a part limit.  A
        terminating zero-item boundary group is required; a block that
        runs out of input first is malformed.

        Width selection: the top two bits of the *first* boundary byte
        select 11-bit distance / 5-bit length (set) or 12 / 4 (clear)
        for the whole block.  Later boundary bytes are recorded in
        stats["boundary_top_bits"] so callers can test, rather than
        assume, whether shipped blocks ever change mode mid-block.
        """
        o = self.offset(address)
        data = self.data
        if o + 2 > len(data):
            raise RomError(f"block at {address:#x} has no framing word")
        first_end = o + 2 + struct.unpack_from("<H", data, o)[0]
        if first_end <= o + 2 or first_end >= len(data):
            raise RomError(f"block at {address:#x}: first part end {first_end:#x} out of range")
        boundary_top_bits = []
        wide = bool(data[first_end] & 0xC0)
        boundary_top_bits.append(data[first_end] & 0xC0)
        if wide:
            dist_mask, shift = 0x07FF, 11
        else:
            dist_mask, shift = 0x0FFF, 12
        out = bytearray()
        i = o + 2
        end = first_end
        left = 8
        parts = 0
        max_distance = 0
        max_length = 0
        while True:
            parts += 1
            if parts > max_parts:
                raise RomError(f"block at {address:#x}: too many parts")
            while i != end:
                if i >= len(data):
                    raise RomError(f"block at {address:#x}: input exhausted in part")
                flags = data[i]
                i += 1
                items, left = left, 8
                for bit in range(items):
                    if flags >> bit & 1:
                        if i + 2 > len(data):
                            raise RomError(f"block at {address:#x}: back-reference past input")
                        word = struct.unpack_from("<H", data, i)[0]
                        i += 2
                        distance = word & dist_mask
                        length = (word >> shift) + 3
                        if distance == 0 or distance > len(out):
                            raise RomError(
                                f"block at {address:#x}: back-reference distance "
                                f"{distance} with {len(out)} bytes produced")
                        max_distance = max(max_distance, distance)
                        max_length = max(max_length, length)
                        start = len(out) - distance
                        for k in range(length):
                            out.append(out[start + k])
                            if len(out) > max_output:
                                raise RomError(f"block at {address:#x}: output limit exceeded")
                    else:
                        if i >= len(data):
                            raise RomError(f"block at {address:#x}: literal past input")
                        out.append(data[i])
                        i += 1
                        if len(out) > max_output:
                            raise RomError(f"block at {address:#x}: output limit exceeded")
            if end >= len(data):
                raise RomError(f"block at {address:#x}: boundary past input")
            items_next = data[end] & 0x3F
            if items_next == 0:
                consumed = end + 1 - o
                stats = {
                    "wide_first_boundary": wide,
                    "parts": parts,
                    "output_size": len(out),
                    "consumed": consumed,
                    "max_distance": max_distance,
                    "max_length": max_length,
                    "boundary_top_bits": boundary_top_bits,
                    "boundary_modes_differ": len(set(boundary_top_bits)) > 1,
                }
                return bytes(out), stats
            if end + 3 > len(data):
                raise RomError(f"block at {address:#x}: next-part word past input")
            next_end = o + struct.unpack_from("<H", data, end + 1)[0]
            if next_end <= end:
                raise RomError(f"block at {address:#x}: part ends not increasing")
            boundary_top_bits.append(data[next_end] & 0xC0 if next_end < len(data) else -1)
            left = items_next
            i = end + 3
            end = next_end


# ---------------------------------------------------------------------------
# Corpus (assembly) symbol / dispatch-table reading -- read-only.
# ---------------------------------------------------------------------------

_AT_RE = re.compile(r"%at\(\$([0-9A-Fa-f]+),\s*\$([0-9A-Fa-f]+)\)")
_LABEL_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*):\s*$")
_DW_RE = re.compile(r"dw\s+lo16\((\w+)\)")


def parse_asm_symbols(corpus_root):
    """Map handler label -> US canonical address from ``%at`` directives.

    The label following a ``%at($US, $JP)`` directive is the routine
    defined at that US address.  This is the only corpus input the
    dispatch verification needs; it reads source, never executes it.
    """
    symbols = {}
    for root, _dirs, files in os.walk(os.path.join(corpus_root, "asm")):
        for name in sorted(files):
            if not name.endswith(".asm"):
                continue
            with open(os.path.join(root, name), encoding="utf-8", errors="replace") as fh:
                pending = None
                for line in fh:
                    m = _AT_RE.search(line)
                    if m:
                        pending = int(m.group(1), 16)
                        continue
                    lm = _LABEL_RE.match(line.strip())
                    if lm and pending is not None:
                        symbols.setdefault(lm.group(1), pending)
                        pending = None
    return symbols


def parse_dispatch_table(corpus_root, asm_relpath, label):
    """Return the handler-name list for a ``dw lo16(...)`` table in asm.

    Reading stops at the first non-blank, non-comment line that is not a
    ``dw lo16`` entry after the table starts.  Adjacent tables are
    therefore not merged.
    """
    path = os.path.join(corpus_root, asm_relpath)
    with open(path, encoding="utf-8") as fh:
        lines = fh.read().splitlines()
    start = None
    for idx, line in enumerate(lines):
        if line.strip() == f"{label}:":
            start = idx
            break
    if start is None:
        raise RomError(f"dispatch table {label} not found in {asm_relpath}")
    entries = []
    for line in lines[start + 1:]:
        m = _DW_RE.search(line)
        if m:
            entries.append(m.group(1))
            continue
        if not line.strip() or line.strip().startswith(";"):
            continue
        break
    if not entries:
        raise RomError(f"dispatch table {label} in {asm_relpath} has no entries")
    return entries


def verify_dispatch_table(rom, table_address, handler_names, symbols):
    """Compare ROM lo16 entries against the asm symbol map.

    Entries are bank-relative: the bank is the table's own bank, so a
    match requires both the low 16 bits and the symbol's bank.
    Returns an aggregate report; mismatches are identified by index
    and handler name, never by dumping the raw table.
    """
    if not handler_names:
        raise RomError("empty dispatch table")
    rom_entries = rom.u16_list(table_address, len(handler_names))
    bank = (table_address >> 16) & 0xFF
    mismatches = []
    unknown_symbols = []
    for idx, (name, value) in enumerate(zip(handler_names, rom_entries)):
        sym = symbols.get(name)
        if sym is None:
            unknown_symbols.append((idx, name))
        elif (sym & 0xFFFF) != value or ((sym >> 16) & 0xFF) != bank:
            mismatches.append((idx, name, sym, value))
    return {
        "table_address": table_address,
        "entries": len(handler_names),
        "matches": len(handler_names) - len(mismatches) - len(unknown_symbols),
        "mismatches": mismatches,
        "unknown_symbols": unknown_symbols,
        "next_address": table_address + 2 * len(handler_names),
        "distinct_handlers": len(set(handler_names)),
    }


# ---------------------------------------------------------------------------
# Field-event script decoding
# ---------------------------------------------------------------------------

# Fixed lengths, transcribed from the length specification recorded in
# R3-content-formats §7.2 / PKG-CEVT §3 and cross-checked against the
# handler return positions for the variable commands below.  Commands
# absent here and not in _variable_length are exactly the 32 commands
# whose dispatch entries are EventUnusedCommand; they have no length.
_FIXED_LENGTHS = {}
for _length, _cmds in [
    (1, [0x00, 0x08, 0x09, 0x0F, 0x17, 0x1B, 0x1D, 0x2A, 0x2B, 0x32, 0x57,
         0x5C, 0x62, 0x68, 0x6A, 0x6C, 0x6D, 0x7E, 0x90, 0x91,
         *range(0xAE, 0xB5), 0xB9, 0xBA, 0xBC, 0xBD, 0xDA, 0xED, 0xEE,
         0xF2, 0xF3, 0xF8, 0xF9, 0xFA]),
    (2, [*range(0x0A, 0x0F), 0x10, 0x11, 0x19, 0x1E, 0x1F, 0x20, 0x25,
         0x26, 0x29, 0x2D, 0x30, 0x31, *range(0x33, 0x3A), 0x3B, 0x3C,
         *range(0x3F, 0x45), 0x47, 0x55, 0x5A, 0x71, 0x72, 0x73, 0x75,
         0x76, 0x77, 0x7C, 0x7D, 0x7F, 0x80, 0x81, 0x82, 0x84, 0x87,
         0x89, 0x8A, 0x8E, 0x8F, 0x94, 0x95, 0x9E, 0x9F,
         *range(0xA6, 0xAE), 0xB5, 0xB6, 0xBB, 0xC1, 0xC2, 0xC7, 0xC8,
         0xCA, 0xCB, 0xD0, 0xD1, 0xD3, 0xD4, 0xD6, 0xE3, 0xE8, 0xEA,
         0xF0, 0xF4]),
    (3, [*range(0x02, 0x08), 0x18, 0x1A, 0x1C, 0x23, 0x24, 0x27, 0x28,
         0x2C, 0x2F, 0x4F, 0x51, 0x52, 0x5B, 0x5D, 0x5E, 0x5F, 0x61,
         *range(0x63, 0x68), 0x69, 0x6B, 0x6F, 0x83, 0x8B, 0x8C, 0x92,
         *range(0x96, 0x9A), 0x9C, 0x9D, 0xA0, 0xA1, 0xB7, 0xC0, 0xC3,
         0xC4, 0xC9, 0xCD, 0xCE, 0xCF, 0xD2, 0xD5, 0xD7, 0xD8, 0xE7,
         0xEB]),
    (4, [0x21, 0x22, 0x50, 0x53, 0x54, 0x56, 0x58, 0x59, 0x60, 0x7A,
         0x9A, 0xB8, 0xCC, 0xEC]),
    (5, [0x12, 0x14, 0x15, 0x16, 0x48, 0x49, 0x4A, 0x4C, 0x4D, 0x7B,
         0x8D, *range(0xDC, 0xE3), 0xE6]),
    (6, [0x13, 0x4B]),
    (7, [0xD9]),
    (8, [0xE4, 0xE5]),
    (18, [0xFE]),
]:
    for _c in _cmds:
        _FIXED_LENGTHS[_c] = _length

# Conditional-jump commands: offset of the distance byte within the
# command.  The target is that byte's absolute position plus its
# unsigned value (distance counted from the byte itself).
_JUMP_AT = {
    0x12: 4, 0x13: 5, 0x14: 4, 0x15: 4, 0x16: 4, 0x18: 2, 0x1A: 2,
    0x27: 2, 0x28: 2, 0xC9: 2, 0xCC: 3, 0xCF: 2, 0xD2: 2,
    **{c: 1 for c in (0x2D, 0x30, 0x31, *range(0x34, 0x3A), 0x3B, 0x3C,
                       *range(0x3F, 0x45))},
}

VARIABLE_COMMANDS = frozenset({0x4E, 0x2E, 0x88, 0xF1, 0xFF})


def command_length(script, at):
    """Length of the instruction at ``at`` in a stripped script.

    ``script`` is the decompressed block with its object-count byte
    removed.  Raises UnknownCommand for bytes with no defined length
    and RomError for truncated operands or a length running past the
    end of the script.
    """
    if at < 0 or at >= len(script):
        raise RomError(f"instruction position {at} outside script of length {len(script)}")
    cmd = script[at]

    def need(n):
        if at + n > len(script):
            raise RomError(f"command ${cmd:02X} at {at} needs {n} bytes, script has {len(script) - at}")

    if cmd in _FIXED_LENGTHS:
        length = _FIXED_LENGTHS[cmd]
        need(length)
        return length
    if cmd == 0x4E:  # COPY: 4 + u16 length field at +4
        need(6)
        length = 4 + struct.unpack_from("<H", script, at + 4)[0]
        if length < 6:
            raise RomError(f"command $4E at {at} has length {length}, "
                           "shorter than its own length field")
        need(length)
        return length
    if cmd == 0x2E:  # palette effect by kind nibble
        need(2)
        kind = script[at + 1] >> 4
        if kind in (4, 5):
            need(6)
            return 6
        if kind == 8:
            need(5)  # u16 length field at +3 requires 5 bytes total
            length = 3 + struct.unpack_from("<H", script, at + 3)[0]
            if length < 5:
                raise RomError(f"command $2E at {at} has length {length}, "
                               "shorter than its own length field")
            need(length)
            return length
        return 2
    if cmd == 0x88:  # object palette effect by kind nibble
        need(2)
        kind = script[at + 1] >> 4
        if kind == 8:
            need(4)  # u16 length field at +2 requires 4 bytes total
            length = 2 + struct.unpack_from("<H", script, at + 2)[0]
            if length < 4:
                raise RomError(f"command $88 at {at} has length {length}, "
                               "shorter than its own length field")
            need(length)
            return length
        return {2: 4, 3: 4, 4: 5, 5: 5}.get(kind, 2)
    if cmd == 0xF1:
        need(2)
        return 3 if script[at + 1] else 2
    if cmd == 0xFF:
        need(2)
        return 5 if script[at + 1] in (0x90, 0x97) else 2
    raise UnknownCommand(f"command ${cmd:02X} at {at} has no defined length")


def traverse(script, objects, *, strict=True, max_steps=100000, stop_at_return=False):
    """Statically traverse a stripped field-event script.

    Entry points are the u16 function-start table after the removed
    count byte: ``objects * 16`` entries, each an offset into
    ``script``.  Returns a report dict.  Only instruction boundaries
    reached from an entry point are decoded; arbitrary bytes are
    never counted as instructions.

    With ``strict=True`` (default) linear fall-through stops at a
    ``$FF`` scene subcommand below $90: its handler returns its own
    position and transfers to a scene program, so fall-through past
    it is not established.  A ``$00`` return is *not* a terminator
    for traversal: it is a one-byte instruction, start-up sets the
    object's next position just past it, and a return resumes a
    saved caller position, so the byte after ``$00`` is a valid
    resumption boundary.  With ``strict=False`` the walk also
    continues past ``$FF`` scene subcommands, mirroring the upstream
    converter's ``commands_of`` model, so the difference between the
    two models is measurable instead of assumed.

    Problems are collected in ``problems`` (kind, position) and the
    affected path stops; traversal of other paths continues.  A
    visited set guarantees termination on cyclic control flow.
    """
    if objects < 0:
        raise RomError("negative object count")
    header_bytes = min(objects * 32, len(script) & ~1)
    header_truncated = objects * 32 > len(script)
    entries = []
    for pos in range(0, header_bytes, 2):
        entries.append(struct.unpack_from("<H", script, pos)[0])

    visited = set()
    command_counts = {}
    problems = []
    seen_problems = set()
    steps = 0
    # Worklist items are (position, origin): 'entry', 'jump', or
    # 'fallthrough'.  The origin distinguishes an entry or branch
    # target that lies past the end of the script from an ordinary
    # linear walk that simply reaches the last byte.
    worklist = [(entry, "entry") for entry in entries]
    while worklist:
        at, origin = worklist.pop()
        # Walk one linear path from `at` until a terminator or a
        # visited boundary, pushing branch targets as new paths.
        while True:
            steps += 1
            if steps > max_steps:
                raise RomError("traversal step limit exceeded")
            if at < 0:
                if ("jump_target_negative", at) not in seen_problems:
                    seen_problems.add(("jump_target_negative", at))
                    problems.append(("jump_target_negative", at))
                break
            if at < header_bytes:
                # A position inside the function-pointer table is
                # not executable code: pointer bytes must never be
                # decoded as instructions.
                kind = "entry_into_header" if origin == "entry" else "target_into_header"
                if (kind, at) not in seen_problems:
                    seen_problems.add((kind, at))
                    problems.append((kind, at))
                break
            if at >= len(script):
                kind = {"entry": "entry_past_end", "jump": "jump_target_past_end"}.get(origin, "fallthrough_past_end")
                if (kind, at) not in seen_problems:
                    seen_problems.add((kind, at))
                    problems.append((kind, at))
                break
            if at in visited:
                break
            try:
                length = command_length(script, at)
            except UnknownCommand:
                if ("unknown_command", at) not in seen_problems:
                    seen_problems.add(("unknown_command", at))
                    problems.append(("unknown_command", at))
                break
            except RomError:
                if ("truncated_command", at) not in seen_problems:
                    seen_problems.add(("truncated_command", at))
                    problems.append(("truncated_command", at))
                break
            visited.add(at)
            cmd = script[at]
            command_counts[cmd] = command_counts.get(cmd, 0) + 1
            if cmd == 0x10:  # unconditional forward, from operand byte
                if at + 1 >= len(script):
                    problems.append(("truncated_command", at))
                    break
                at = at + 1 + script[at + 1]
                origin = "jump"
                continue
            if cmd == 0x11:  # unconditional back
                if at + 1 >= len(script):
                    problems.append(("truncated_command", at))
                    break
                at = at + 1 - script[at + 1]
                origin = "jump"
                continue
            if cmd in _JUMP_AT:
                jump_pos = at + _JUMP_AT[cmd]
                if jump_pos >= len(script):
                    problems.append(("truncated_command", at))
                    break
                worklist.append((jump_pos + script[jump_pos], "jump"))
                at += length
                origin = "fallthrough"
                continue
            if cmd == 0xB2:
                # EventStayHere hands back its own position forever;
                # fall-through past it is never established.
                break
            if stop_at_return and cmd == 0x00:
                # Conservative control-flow population: $00 resumes a
                # saved caller position (or rests at level 7); it
                # never falls through in execution.  Structural
                # discovery (the default) still walks past it, as
                # the converter does, to find function bodies that
                # may be entered by call or by entry point.
                break
            if strict and cmd == 0xFF and script[at + 1] < 0x90:
                break
            at += length
            origin = "fallthrough"
    return {
        "objects": objects,
        "entries": entries,
        "header_truncated": header_truncated,
        "visited": sorted(visited),
        "command_counts": {f"{k:02X}": v for k, v in sorted(command_counts.items())},
        "instructions_visited": len(visited),
        "problems": problems,
        "strict": strict,
    }
