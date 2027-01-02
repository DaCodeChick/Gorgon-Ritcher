#!/usr/bin/env python3
"""Non-payload verification of the authorized M10 offline conversion."""

from __future__ import annotations

import argparse
import hashlib
import json
import platform
import shutil
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

ExpectedSize = 4194304
ExpectedSHA256 = "06d1c2b06b716052c5596aaa0c2e5632a027fee1a9a28439e509f813c30829a9"
ExpectedSHA1 = "de5822f4f2f7a55acb8926d4c0eaa63d5d989312"
ExpectedCRC32 = 0x2D206BF7
CampaignID = "ct.us.core:campaign.definition/us_reference"


def Run(command: list[str], *, expect: int = 0, stdin: bytes | None = None) -> subprocess.CompletedProcess[bytes]:
    process = subprocess.run(command, input=stdin, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    if process.returncode != expect:
        raise SystemExit(
            f"command failed ({process.returncode}, expected {expect}): {command[0]}\n"
            f"stdout: {process.stdout.decode('utf-8', 'replace')[:500]}\n"
            f"stderr: {process.stderr.decode('utf-8', 'replace')[:500]}"
        )
    return process


def HashFile(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def TreeDigest(root: Path) -> tuple[str, int, int]:
    digest = hashlib.sha256()
    total_bytes = 0
    count = 0
    for path in sorted(p for p in root.rglob("*") if p.is_file()):
        relative = path.relative_to(root).as_posix()
        content_hash = HashFile(path)
        size = path.stat().st_size
        total_bytes += size
        count += 1
        digest.update(f"{relative}\0{content_hash}\n".encode("ascii"))
    return digest.hexdigest(), count, total_bytes


def ParseFields(text: str) -> dict[str, str]:
    fields: dict[str, str] = {}
    for line in text.splitlines():
        parts = line.split(" ", 1)
        if len(parts) == 2:
            fields[parts[0]] = parts[1]
    return fields


def Main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--converter", required=True)
    parser.add_argument("--headless", required=True)
    parser.add_argument("--persistence", required=True)
    parser.add_argument("--rom", required=True)
    parser.add_argument("--work-dir")
    options = parser.parse_args()

    rom_path = Path(options.rom).expanduser().resolve()
    if not rom_path.is_file():
        raise SystemExit("authorized input image is absent")
    size = rom_path.stat().st_size
    sha256 = HashFile(rom_path)
    sha1 = hashlib.sha1(rom_path.read_bytes()).hexdigest()
    with rom_path.open("rb") as stream:
        crc32 = zlib.crc32(stream.read()) & 0xFFFFFFFF
    if (size, sha256, sha1, crc32) != (ExpectedSize, ExpectedSHA256, ExpectedSHA1, ExpectedCRC32):
        raise SystemExit(
            f"authorized identity mismatch: size={size} sha256={sha256} sha1={sha1} crc32={crc32:08X}"
        )

    identify = Run([options.converter, "identify", "--rom", str(rom_path)]).stdout.decode()
    expected_identify = (
        "status supported\n"
        "supported true\n"
        f"size {ExpectedSize}\n"
        f"sha256 {ExpectedSHA256}\n"
        f"legacyDigest {ExpectedSHA1}\n"
        f"crc32 {ExpectedCRC32:08X}\n"
        "mapMode 0x31\n"
        "chipType 0x02\n"
        "revision 0x00\n"
        "developer 0x33\n"
        "complement 0x8773\n"
        "checksum 0x788C\n"
    )
    if not identify.startswith(expected_identify):
        raise SystemExit("converter identification did not match the independently verified identity")

    work_root = Path(options.work_dir).resolve() if options.work_dir else Path(
        tempfile.mkdtemp(prefix="ct_m10_actual_")
    )
    if work_root == rom_path.parent or rom_path.is_relative_to(work_root) or work_root.is_relative_to(rom_path.parent):
        raise SystemExit("work directory must be outside the input image directory")
    work_root.mkdir(parents=True, exist_ok=True)
    first = work_root / "converted_first"
    second = work_root / "converted_second"
    for path in (first, second):
        if path.exists():
            shutil.rmtree(path)

    start = time.monotonic()
    convert_first = Run([options.converter, "convert", "--rom", str(rom_path), "--out", str(first)])
    first_elapsed = time.monotonic() - start
    start = time.monotonic()
    Run([options.converter, "convert", "--rom", str(rom_path), "--out", str(second)])
    second_elapsed = time.monotonic() - start
    if convert_first.stderr:
        raise SystemExit("converter wrote unexpected stderr during conversion")
    convert_fields = ParseFields(convert_first.stdout.decode())
    if convert_fields.get("converted") != "true":
        raise SystemExit("converter did not report a completed conversion")

    first_digest, file_count, total_bytes = TreeDigest(first)
    second_digest, second_count, second_bytes = TreeDigest(second)
    if (first_digest, file_count, total_bytes) != (second_digest, second_count, second_bytes):
        raise SystemExit("repeated conversion output is not byte-identical")

    validate = ParseFields(
        Run([options.converter, "validate", "--content", str(first)]).stdout.decode()
    )
    provenance = ParseFields(
        Run([options.converter, "provenance", "--content", str(first)]).stdout.decode()
    )
    coverage_text = Run([options.converter, "coverage", "--content", str(first)]).stdout.decode()
    coverage_rows = coverage_text.splitlines()[1:]
    diagnostics = ParseFields(
        Run([options.converter, "diagnostics", "--content", str(first)]).stdout.decode()
    )
    if validate.get("valid") != "true" or provenance.get("valid") != "true":
        raise SystemExit("native content or provenance validation failed")
    for key in ("revision", "converter", "nativeDefinitions", "provenanceRecords", "coverageRows", "diagnostics"):
        if validate.get(key) is None:
            raise SystemExit(f"validation output is missing {key}")
    if len(coverage_rows) != 24:
        raise SystemExit("coverage report does not contain all 24 family rows")

    headless_command = [
        options.headless,
        "--campaign-root",
        str(first),
        "--campaign-id",
        CampaignID,
        "--seed",
        "42",
        "--dump-presentation",
        "--dump-trace",
    ]
    plain = Run(headless_command)
    if plain.stderr:
        raise SystemExit("headless wrote unexpected stderr")
    headless_text = plain.stdout.decode("utf-8", "replace")
    for marker in (
        "campaign_id=ct.us.core:campaign.definition/us_reference",
        "field_state place=place_000 leader=0,0",
        "presentation_text key=",
    ):
        if marker not in headless_text:
            raise SystemExit(f"headless output is missing expected marker {marker}")
    repeat = Run(headless_command)
    if repeat.stdout != plain.stdout:
        raise SystemExit("headless output is not deterministic")

    if platform.system() != "Darwin" or shutil.which("sandbox-exec") is None:
        raise SystemExit("OS-level ROM-access denial requires macOS sandbox-exec on this host")
    escaped_rom = str(rom_path).replace("\\", "\\\\").replace('"', '\\"')
    sandbox_profile = f'(version 1)(allow default)(deny file-read* (literal "{escaped_rom}"))'
    probe = Run(["sandbox-exec", "-p", sandbox_profile, "/bin/cat", str(rom_path)], expect=1)
    probe_error = probe.stderr.decode("utf-8", "replace")
    if "Operation not permitted" not in probe_error:
        raise SystemExit("sandbox probe did not prove ROM read denial")
    sandboxed = Run(["sandbox-exec", "-p", sandbox_profile, *headless_command])
    if sandboxed.stderr or sandboxed.stdout != plain.stdout:
        raise SystemExit("sandboxed headless consumption failed or differed from plain consumption")

    linked = Run(["otool", "-L", options.headless]).stdout.decode()
    if "converter" in linked.lower():
        raise SystemExit("headless executable links converter code")
    persistence_linked = Run(["otool", "-L", options.persistence]).stdout.decode()
    if "converter" in persistence_linked.lower():
        raise SystemExit("persistence executable links converter code")

    save_path = work_root / "converted.save"
    if save_path.exists():
        save_path.unlink()
    create = Run(
        [
            options.persistence,
            "--command",
            "create",
            "--campaign-root",
            str(first),
            "--campaign-id",
            CampaignID,
            "--seed",
            "42",
            "--advance",
            "1",
            "--out",
            str(save_path),
        ]
    )
    load = Run(
        [
            options.persistence,
            "--command",
            "load",
            "--campaign-root",
            str(first),
            "--campaign-id",
            CampaignID,
            "--save",
            str(save_path),
        ]
    )
    load_text = load.stdout.decode()
    if "compatibility disposition=directly_compatible" not in load_text or "loaded lifecycle=active" not in load_text:
        raise SystemExit("converted content persistence boundary did not load cleanly")
    if "missing_profile" in create.stderr.decode():
        raise SystemExit("converted content lacks a persistence profile")

    result = {
        "input": {
            "size": size,
            "sha256": sha256,
            "sha1": sha1,
            "crc32": f"{crc32:08X}",
            "identification": "supported",
            "detail": convert_fields.get("conversion", "converted"),
        },
        "conversion": {
            "files": file_count,
            "bytes": total_bytes,
            "tree_sha256": first_digest,
            "deterministic": True,
            "first_elapsed_seconds": round(first_elapsed, 3),
            "second_elapsed_seconds": round(second_elapsed, 3),
            "summary_sha256": HashFile(first / "conversion/summary.ctsummary"),
            "provenance_file_sha256": HashFile(first / "conversion/provenance.ctprov"),
            "coverage_file_sha256": HashFile(first / "conversion/coverage.ctcov"),
            "diagnostics_file_sha256": HashFile(first / "conversion/diagnostics.ctdiag"),
        },
        "validation": {
            "revision": validate["revision"],
            "converter": validate["converter"],
            "native_definitions": int(validate["nativeDefinitions"]),
            "provenance_records": int(validate["provenanceRecords"]),
            "coverage_rows": int(validate["coverageRows"]),
            "diagnostics": int(validate["diagnostics"]),
        },
        "provenance": {
            "records": int(provenance["records"]),
            "native_identities": int(provenance["nativeIdentities"]),
            "source_origins": int(provenance["sourceOrigins"]),
            "derived_origins": int(provenance["derivedOrigins"]),
            "generated_origins": int(provenance["generatedOrigins"]),
        },
        "coverage": coverage_rows,
        "runtime": {
            "headless_exit": 0,
            "headless_output_sha256": hashlib.sha256(plain.stdout).hexdigest(),
            "headless_output_bytes": len(plain.stdout),
            "sandbox_probe_exit": 1,
            "sandbox_probe_denied": True,
            "sandboxed_headless_exit": 0,
            "sandboxed_output_identical": True,
            "headless_links_converter": False,
            "persistence_links_converter": False,
            "persistence_create_exit": 0,
            "persistence_load_exit": 0,
            "save_sha256": HashFile(save_path),
        },
    }
    print(json.dumps(result, indent=2, sort_keys=True))
    if options.work_dir:
        print(f"work directory retained for inspection: {work_root}")
    else:
        shutil.rmtree(work_root, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(Main())
