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
EditArtifact = "ct_us_presentation_text_00.ctpkg"
EditDefinition = "ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000"
EditMarker = "M10 closure edit"
EditMarkerEncoded = "M10%20closure%20edit"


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


def TreeFiles(root: Path) -> dict[str, str]:
    return {
        path.relative_to(root).as_posix(): HashFile(path)
        for path in sorted(p for p in root.rglob("*") if p.is_file())
    }


def TreeDigest(root: Path) -> tuple[str, int, int]:
    digest = hashlib.sha256()
    total_bytes = 0
    count = 0
    for relative, content_hash in TreeFiles(root).items():
        path = root / relative
        size = path.stat().st_size
        total_bytes += size
        count += 1
        digest.update(f"{relative}\0{content_hash}\n".encode("ascii"))
    return digest.hexdigest(), count, total_bytes


def TreeDigestFromFiles(files: dict[str, str]) -> tuple[str, int]:
    digest = hashlib.sha256()
    for relative, content_hash in files.items():
        digest.update(f"{relative}\0{content_hash}\n".encode("ascii"))
    return digest.hexdigest(), len(files)


def ParseFields(text: str) -> dict[str, str]:
    fields: dict[str, str] = {}
    for line in text.splitlines():
        parts = line.split(" ", 1)
        if len(parts) == 2:
            fields[parts[0]] = parts[1]
    return fields


def ParseSummary(path: Path) -> tuple[str, str, dict[str, str]]:
    lines = path.read_text(encoding="utf-8").splitlines()
    if not lines or lines[0] != "ct-conversion-summary-v1" or len(lines) < 3:
        raise SystemExit("conversion summary header is malformed")
    if not lines[1].startswith('revision="') or not lines[1].endswith('"'):
        raise SystemExit("conversion summary revision field is malformed")
    if not lines[2].startswith('converter="') or not lines[2].endswith('"'):
        raise SystemExit("conversion summary converter field is malformed")
    revision = lines[1][len('revision="') : -1]
    converter = lines[2][len('converter="') : -1]
    artifacts: dict[str, str] = {}
    for line in lines[3:]:
        if not line.startswith("artifact "):
            raise SystemExit("conversion summary artifact line is malformed")
        parts = line.split('"')
        if len(parts) != 5 or parts[0] != "artifact " or parts[2] != " " or parts[1] in artifacts:
            raise SystemExit("conversion summary artifact entry is malformed")
        artifacts[parts[1]] = parts[3]
    return revision, converter, artifacts


def CheckPublicationFields(fields: dict[str, str], *, previous_moved: str) -> None:
    publication = fields.get("publication", "")
    expected = (
        "disposition=published "
        "published=1 "
        f"previous_moved={previous_moved} "
        "previous_restored=0 "
        "previous_at_destination=0 "
        "previous_recoverable=0 "
        "cleanup_complete=1 "
        "staging_artifacts_remain=0 "
        "recovery_recommended=0 "
        "retry_may_overwrite_recoverable=0"
    )
    if publication != expected:
        raise SystemExit("converter publication line did not report clean publication")


def EditTextDefinition(package_path: Path, definition_id: str, marker: str) -> None:
    lines = package_path.read_text(encoding="utf-8").splitlines(keepends=True)
    header = f"definition {definition_id}"
    start = next((index for index, line in enumerate(lines) if line.strip() == header), None)
    if start is None:
        raise SystemExit("target native presentation text definition is absent")
    replaced = 0
    for index in range(start + 1, len(lines)):
        stripped = lines[index].strip()
        if stripped == "end":
            break
        if stripped.startswith("default_text "):
            indent = lines[index][: len(lines[index]) - len(lines[index].lstrip(" "))]
            lines[index] = f'{indent}default_text "{marker}"\n'
            replaced += 1
    if replaced != 1:
        raise SystemExit("target native presentation text default_text field was not uniquely replaced")
    package_path.write_text("".join(lines), encoding="utf-8")


def SandboxQuote(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def AssertNoConversionArtifacts(root: Path) -> None:
    for path in root.rglob("*"):
        if path.name.startswith(".ctconvert-stage-") or path.name.startswith(".ctconvert-backup-"):
            raise SystemExit("conversion staging or backup artifact was created during runtime activity")


def CheckSaveIdentity(save_path: Path) -> None:
    text = save_path.read_text(encoding="utf-8", errors="replace")
    if CampaignID not in text or 'package "ct_us_' not in text or "content_revision" not in text:
        raise SystemExit("save artifact does not record native campaign identities")
    for forbidden in ("source_offset", "conversion/provenance", "conversion/summary"):
        if forbidden in text:
            raise SystemExit("save artifact contains original source metadata identifiers")


def Main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--converter", required=True)
    parser.add_argument("--headless", required=True)
    parser.add_argument("--persistence", required=True)
    parser.add_argument("--rom", required=True)
    parser.add_argument("--work-dir")
    options = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[2]
    rom_path = Path(options.rom).expanduser().resolve()
    converter_path = Path(options.converter).resolve()
    headless_path = Path(options.headless).resolve()
    persistence_path = Path(options.persistence).resolve()
    if not rom_path.is_file():
        raise SystemExit("authorized input image is absent")
    for runtime_path in (converter_path, headless_path, persistence_path):
        if not runtime_path.is_file():
            raise SystemExit("requested executable is absent")
    converter_sha256 = HashFile(converter_path)
    headless_sha256 = HashFile(headless_path)
    persistence_sha256 = HashFile(persistence_path)

    def VerifyRomIdentity() -> tuple[int, str, str, int]:
        size = rom_path.stat().st_size
        sha256 = HashFile(rom_path)
        sha1 = hashlib.sha1(rom_path.read_bytes()).hexdigest()
        with rom_path.open("rb") as stream:
            crc32 = zlib.crc32(stream.read()) & 0xFFFFFFFF
        if (size, sha256, sha1, crc32) != (ExpectedSize, ExpectedSHA256, ExpectedSHA1, ExpectedCRC32):
            raise SystemExit(
                f"authorized identity mismatch: size={size} sha256={sha256} sha1={sha1} crc32={crc32:08X}"
            )
        return size, sha256, sha1, crc32

    size, sha256, sha1, crc32 = VerifyRomIdentity()

    identify = Run([str(converter_path), "identify", "--rom", str(rom_path)]).stdout.decode()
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
    if (
        work_root == rom_path.parent
        or rom_path.is_relative_to(work_root)
        or work_root.is_relative_to(rom_path.parent)
    ):
        raise SystemExit("work directory must be outside the input image directory")
    if work_root == repo_root or work_root.is_relative_to(repo_root):
        raise SystemExit("work directory must be outside the repository worktree")
    work_root.mkdir(parents=True, exist_ok=True)
    first = work_root / "converted_first"
    second = work_root / "converted_second"
    edited = work_root / "edited"
    save_path = work_root / "converted.save"
    edited_save_path = work_root / "edited.save"
    for path in (first, second, edited):
        if path.exists():
            shutil.rmtree(path)
    for path in (save_path, edited_save_path):
        if path.exists():
            path.unlink()

    start = time.monotonic()
    convert_first = Run([str(converter_path), "convert", "--rom", str(rom_path), "--out", str(first)])
    first_elapsed = time.monotonic() - start
    start = time.monotonic()
    convert_second = Run([str(converter_path), "convert", "--rom", str(rom_path), "--out", str(second)])
    second_elapsed = time.monotonic() - start
    if convert_first.stderr or convert_second.stderr:
        raise SystemExit("converter wrote unexpected stderr during conversion")
    convert_fields = ParseFields(convert_first.stdout.decode())
    second_fields = ParseFields(convert_second.stdout.decode())
    if convert_fields.get("converted") != "true" or second_fields.get("converted") != "true":
        raise SystemExit("converter did not report a completed conversion")
    CheckPublicationFields(convert_fields, previous_moved="0")
    CheckPublicationFields(second_fields, previous_moved="0")

    first_digest, file_count, total_bytes = TreeDigest(first)
    second_digest, second_count, second_bytes = TreeDigest(second)
    if (first_digest, file_count, total_bytes) != (second_digest, second_count, second_bytes):
        raise SystemExit("repeated conversion output is not byte-identical")

    validate = ParseFields(
        Run([str(converter_path), "validate", "--content", str(first)]).stdout.decode()
    )
    provenance = ParseFields(
        Run([str(converter_path), "provenance", "--content", str(first)]).stdout.decode()
    )
    coverage_text = Run([str(converter_path), "coverage", "--content", str(first)]).stdout.decode()
    coverage_rows = coverage_text.splitlines()[1:]
    diagnostics = ParseFields(
        Run([str(converter_path), "diagnostics", "--content", str(first)]).stdout.decode()
    )
    if validate.get("valid") != "true" or provenance.get("valid") != "true":
        raise SystemExit("native content or provenance validation failed")
    for key in ("revision", "converter", "nativeDefinitions", "provenanceRecords", "coverageRows", "diagnostics"):
        if validate.get(key) is None:
            raise SystemExit(f"validation output is missing {key}")
    if validate.get("authorModified") != "false" or validate.get("modifiedArtifacts") != "0":
        raise SystemExit("fresh conversion reported unexpected modified artifacts")
    if len(coverage_rows) != 24:
        raise SystemExit("coverage report does not contain all 24 family rows")

    summary_revision, summary_converter, summary_artifacts = ParseSummary(
        first / "conversion/summary.ctsummary"
    )
    if summary_revision != validate.get("revision") or summary_converter != validate.get("converter"):
        raise SystemExit("conversion summary identity does not match validation")
    first_files = TreeFiles(first)
    for relative, recorded_hash in summary_artifacts.items():
        if first_files.get(relative) != recorded_hash:
            raise SystemExit("converted artifact differs from its recorded conversion hash")
    if set(first_files) - set(summary_artifacts) != {"conversion/summary.ctsummary"}:
        raise SystemExit("conversion summary does not cover the generated artifact set")
    provenance_hash = first_files["conversion/provenance.ctprov"]
    summary_hash = first_files["conversion/summary.ctsummary"]

    def HeadlessCommand(root: Path) -> list[str]:
        return [
            str(headless_path),
            "--campaign-root",
            str(root),
            "--campaign-id",
            CampaignID,
            "--seed",
            "42",
            "--dump-presentation",
            "--dump-trace",
        ]

    plain = Run(HeadlessCommand(first))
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
    if EditMarker in headless_text or EditMarkerEncoded in headless_text:
        raise SystemExit("unmodified runtime output unexpectedly contains the edit marker")
    repeat = Run(HeadlessCommand(first))
    if repeat.stdout != plain.stdout:
        raise SystemExit("headless output is not deterministic")

    # The synchronous converter process has terminated before any editing or runtime launch.
    if HashFile(converter_path) != converter_sha256:
        raise SystemExit("converter executable changed during conversion")

    shutil.copytree(first, edited)
    edited_artifact = edited / EditArtifact
    original_edited_hash = HashFile(edited_artifact)
    recorded_edit_hash = summary_artifacts.get(EditArtifact)
    if recorded_edit_hash is None or recorded_edit_hash != original_edited_hash:
        raise SystemExit("editing target artifact is absent from the conversion summary")
    EditTextDefinition(edited_artifact, EditDefinition, EditMarker)
    edited_artifact_hash = HashFile(edited_artifact)
    if edited_artifact_hash == original_edited_hash:
        raise SystemExit("author edit did not change the native package bytes")

    edited_files = TreeFiles(edited)
    changed_artifacts = sorted(
        relative
        for relative in set(first_files) | set(edited_files)
        if first_files.get(relative) != edited_files.get(relative)
    )
    if changed_artifacts != [EditArtifact]:
        raise SystemExit("author edit changed artifacts beyond the intended native definition")
    if edited_files["conversion/provenance.ctprov"] != provenance_hash:
        raise SystemExit("author edit modified conversion provenance")
    if edited_files["conversion/summary.ctsummary"] != summary_hash:
        raise SystemExit("author edit modified conversion summary")
    if summary_artifacts[EditArtifact] == edited_artifact_hash:
        raise SystemExit("edited artifact hash matches its original conversion hash")

    edited_run = Run(HeadlessCommand(edited))
    if edited_run.stderr:
        raise SystemExit("edited content headless wrote unexpected stderr")
    edited_text = edited_run.stdout.decode("utf-8", "replace")
    marker_lines = [
        line
        for line in edited_text.splitlines()
        if EditMarker in line or EditMarkerEncoded in line
    ]
    if (
        not marker_lines
        or edited_run.stdout == plain.stdout
        or "dialogue_list00_entry0000" not in edited_text
    ):
        raise SystemExit("author edit did not produce the intended observable runtime change")
    for marker in (
        "campaign_id=ct.us.core:campaign.definition/us_reference",
        "field_state place=place_000 leader=0,0",
    ):
        if marker not in edited_text:
            raise SystemExit(f"edited headless output is missing expected marker {marker}")

    if HashFile(headless_path) != headless_sha256 or HashFile(persistence_path) != persistence_sha256:
        raise SystemExit("runtime executable hash changed after content editing")

    if platform.system() != "Darwin" or shutil.which("sandbox-exec") is None:
        raise SystemExit("OS-level ROM-access denial requires macOS sandbox-exec on this host")
    corpus_root = repo_root / "docs" / "research"
    corpus_probe_path = corpus_root / "packages" / "PKG-CFIELD.md"
    if not corpus_probe_path.is_file():
        raise SystemExit("research corpus probe file is absent")
    sandbox_profile = (
        "(version 1)"
        "(allow default)"
        f"(deny file-read* (literal {SandboxQuote(str(rom_path))}))"
        f"(deny file-read* (subpath {SandboxQuote(str(corpus_root))}))"
        f"(deny process-exec (literal {SandboxQuote(str(converter_path))}))"
        f"(deny file-read* (literal {SandboxQuote(str(converter_path))}))"
    )
    probe = Run(["sandbox-exec", "-p", sandbox_profile, "/bin/cat", str(rom_path)], expect=1)
    if "Operation not permitted" not in probe.stderr.decode("utf-8", "replace"):
        raise SystemExit("sandbox probe did not prove ROM read denial")
    corpus_probe = Run(
        ["sandbox-exec", "-p", sandbox_profile, "/bin/cat", str(corpus_probe_path)], expect=1
    )
    if "Operation not permitted" not in corpus_probe.stderr.decode("utf-8", "replace"):
        raise SystemExit("sandbox probe did not prove corpus read denial")
    converter_probe = subprocess.run(
        ["sandbox-exec", "-p", sandbox_profile, str(converter_path), "identify", "--rom", str(rom_path)],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if (
        converter_probe.returncode == 0
        or "Operation not permitted" not in converter_probe.stderr.decode("utf-8", "replace")
    ):
        raise SystemExit("sandbox probe did not prove converter execution denial")

    unmodified_launch_count = 3
    edited_launch_count = 3
    for _ in range(unmodified_launch_count):
        sandboxed = Run(["sandbox-exec", "-p", sandbox_profile, *HeadlessCommand(first)])
        if sandboxed.stderr or sandboxed.stdout != plain.stdout:
            raise SystemExit("sandboxed unmodified launch failed or differed from baseline")
    for _ in range(edited_launch_count):
        sandboxed = Run(["sandbox-exec", "-p", sandbox_profile, *HeadlessCommand(edited)])
        if sandboxed.stderr or sandboxed.stdout != edited_run.stdout:
            raise SystemExit("sandboxed edited launch failed to preserve the author edit")

    if TreeDigest(first) != (first_digest, file_count, total_bytes):
        raise SystemExit("ordinary runtime launches modified the original converted artifact")
    if TreeDigest(edited) != (TreeDigestFromFiles(edited_files)[0], len(edited_files), sum(
        (edited / relative).stat().st_size for relative in edited_files
    )):
        raise SystemExit("ordinary runtime launches modified the edited native content")
    AssertNoConversionArtifacts(work_root)

    linked = Run(["otool", "-L", str(headless_path)]).stdout.decode()
    if "converter" in linked.lower():
        raise SystemExit("headless executable links converter code")
    persistence_linked = Run(["otool", "-L", str(persistence_path)]).stdout.decode()
    if "converter" in persistence_linked.lower():
        raise SystemExit("persistence executable links converter code")

    def PersistenceCommands(root: Path, destination: Path) -> tuple[list[str], list[str]]:
        create_command = [
            str(persistence_path),
            "--command",
            "create",
            "--campaign-root",
            str(root),
            "--campaign-id",
            CampaignID,
            "--seed",
            "42",
            "--advance",
            "1",
            "--out",
            str(destination),
        ]
        load_command = [
            str(persistence_path),
            "--command",
            "load",
            "--campaign-root",
            str(root),
            "--campaign-id",
            CampaignID,
            "--save",
            str(destination),
        ]
        return create_command, load_command

    original_create_command, original_load_command = PersistenceCommands(first, save_path)
    edited_create_command, edited_load_command = PersistenceCommands(edited, edited_save_path)
    create = Run(["sandbox-exec", "-p", sandbox_profile, *original_create_command])
    if create.stderr:
        raise SystemExit("sandboxed persistence create wrote unexpected stderr")
    load = Run(["sandbox-exec", "-p", sandbox_profile, *original_load_command])
    load_text = load.stdout.decode()
    if (
        load.stderr
        or "compatibility disposition=directly_compatible" not in load_text
        or "loaded lifecycle=active" not in load_text
    ):
        raise SystemExit("converted content persistence boundary did not load cleanly")
    CheckSaveIdentity(save_path)
    edited_create = Run(["sandbox-exec", "-p", sandbox_profile, *edited_create_command])
    if edited_create.stderr:
        raise SystemExit("sandboxed edited persistence create wrote unexpected stderr")
    edited_load = Run(["sandbox-exec", "-p", sandbox_profile, *edited_load_command])
    edited_load_text = edited_load.stdout.decode()
    if (
        edited_load.stderr
        or "compatibility disposition=directly_compatible" not in edited_load_text
        or "loaded lifecycle=active" not in edited_load_text
    ):
        raise SystemExit("edited content persistence boundary did not load cleanly")
    CheckSaveIdentity(edited_save_path)

    if TreeDigest(first) != (first_digest, file_count, total_bytes):
        raise SystemExit("runtime or persistence activity modified the original converted artifact")
    if TreeDigest(edited) != (TreeDigestFromFiles(edited_files)[0], len(edited_files), sum(
        (edited / relative).stat().st_size for relative in edited_files
    )):
        raise SystemExit("runtime or persistence activity modified the edited native content")
    AssertNoConversionArtifacts(work_root)
    if HashFile(headless_path) != headless_sha256 or HashFile(persistence_path) != persistence_sha256:
        raise SystemExit("runtime executable changed after repeated startup verification")
    if HashFile(converter_path) != converter_sha256:
        raise SystemExit("converter executable changed during verification")

    VerifyRomIdentity()

    result = {
        "input": {
            "size": size,
            "sha256": sha256,
            "sha1": sha1,
            "crc32": f"{crc32:08X}",
            "identification": "supported",
            "detail": "converted",
            "unchanged_after_verification": True,
        },
        "conversion": {
            "files": file_count,
            "bytes": total_bytes,
            "tree_sha256": first_digest,
            "deterministic": True,
            "first_elapsed_seconds": round(first_elapsed, 3),
            "second_elapsed_seconds": round(second_elapsed, 3),
            "summary_sha256": summary_hash,
            "provenance_file_sha256": provenance_hash,
            "coverage_file_sha256": HashFile(first / "conversion/coverage.ctcov"),
            "diagnostics_file_sha256": HashFile(first / "conversion/diagnostics.ctdiag"),
            "summary_artifact_count": len(summary_artifacts),
            "summary_matches_generated_artifacts": True,
            "publication_disposition": convert_fields.get("publication", "")
            .split("=", 1)[1]
            .split(" ", 1)[0],
            "publication_clean": True,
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
            "converter_sha256": converter_sha256,
            "headless_sha256": headless_sha256,
            "persistence_sha256": persistence_sha256,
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
        "editing": {
            "artifact": EditArtifact,
            "definition": EditDefinition,
            "marker": EditMarker,
            "original_artifact_sha256": original_edited_hash,
            "edited_artifact_sha256": edited_artifact_hash,
            "summary_recorded_original_sha256": recorded_edit_hash,
            "changed_artifact_count": len(changed_artifacts),
            "changed_artifacts": changed_artifacts,
            "provenance_unchanged": True,
            "summary_unchanged": True,
            "baseline_output_sha256": hashlib.sha256(plain.stdout).hexdigest(),
            "baseline_output_bytes": len(plain.stdout),
            "edited_output_sha256": hashlib.sha256(edited_run.stdout).hexdigest(),
            "edited_output_bytes": len(edited_run.stdout),
            "semantic_change_observed": True,
            "runtime_executable_unchanged": True,
            "converter_invoked_after_edit": False,
            "rom_unchanged": True,
            "original_conversion_artifact_unchanged": True,
        },
        "repeated_startup": {
            "sandbox_denies_rom_read": True,
            "sandbox_denies_corpus_read": True,
            "sandbox_denies_converter_exec": True,
            "unmodified_launch_count": unmodified_launch_count,
            "edited_launch_count": edited_launch_count,
            "all_launch_outputs_deterministic": True,
            "original_tree_unchanged": True,
            "edited_tree_unchanged": True,
            "conversion_artifacts_created": False,
            "converter_invoked": False,
        },
        "save_load": {
            "sandboxed": True,
            "original_create_exit": 0,
            "original_load_exit": 0,
            "original_save_sha256": HashFile(save_path),
            "edited_create_exit": 0,
            "edited_load_exit": 0,
            "edited_save_sha256": HashFile(edited_save_path),
            "native_identities_recorded": True,
            "rom_offsets_absent": True,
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
