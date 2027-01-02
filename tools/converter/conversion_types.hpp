#pragma once

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/// @brief Offline source identification, extraction, semantic modeling and native emission.
namespace CT::Conversion
{

/// @brief Converter implementation version recorded in provenance and reports.
inline constexpr std::string_view ConverterVersion = "0.1.0-m10";
/// @brief Converter provenance schema version token.
inline constexpr std::string_view ProvenanceSchemaVersion = "ct-conversion-provenance-v1";
/// @brief Converter coverage report schema version token.
inline constexpr std::string_view CoverageSchemaVersion = "ct-conversion-coverage-v1";
/// @brief Converter diagnostic report schema version token.
inline constexpr std::string_view DiagnosticsSchemaVersion = "ct-conversion-diagnostics-v1";
/// @brief Stable native namespace root for converted definitions.
inline constexpr std::string_view NativeNamespaceRoot = "ct.us";

/// @brief Explicit defensive bounds for untrusted source input and conversion work.
struct ConversionLimits final
{
  /// @brief Maximum accepted input file size.
  std::size_t maxInputBytes{4u * 1024u * 1024u};
  /// @brief Maximum compressed input bytes examined for one stream.
  std::size_t maxCompressedInputBytes{256u * 1024u};
  /// @brief Maximum decompressed output bytes for one stream.
  std::size_t maxDecompressedBytes{256u * 1024u};
  /// @brief Maximum decompressed framing parts for one stream.
  std::size_t maxCompressedParts{4096};
  /// @brief Maximum pointer-table entries read for one table.
  std::size_t maxPointerEntries{4096};
  /// @brief Maximum source records examined for one family.
  std::size_t maxFamilyRecords{8192};
  /// @brief Maximum text bytes decoded for one text record.
  std::size_t maxTextBytes{1024};
  /// @brief Maximum script instructions analyzed for one entry function.
  std::size_t maxScriptInstructions{512};
  /// @brief Maximum control-flow nodes tracked for one script.
  std::size_t maxControlFlowNodes{1024};
  /// @brief Maximum native definitions emitted by one package.
  std::size_t maxNativeDefinitionsPerPackage{1024};
  /// @brief Maximum native definitions emitted across all packages.
  std::size_t maxNativeDefinitionsTotal{4096};
  /// @brief Maximum provenance records retained.
  std::size_t maxProvenanceRecords{16384};
  /// @brief Maximum diagnostics retained.
  std::size_t maxDiagnostics{16384};
  /// @brief Maximum generated script source bytes per file.
  std::size_t maxGeneratedSourceBytes{64u * 1024u};
  /// @brief Maximum output files written by one conversion.
  std::size_t maxOutputFiles{256};
  /// @brief Maximum total output bytes written by one conversion.
  std::size_t maxOutputBytes{8u * 1024u * 1024u};
};

/// @brief Failure classification for structured conversion diagnostics.
enum class DiagnosticCategory : std::uint8_t
{
  MalformedInput,
  UnknownSourceConstruct,
  KnownUnsupportedConstruct,
  UnsupportedRevision,
  MissingSemanticMapping,
  MissingNativeCapability,
  UnresolvedReference,
  ResourceExhausted,
  InternalDefect,
};

/// @brief Returns the stable lowercase token for a diagnostic category.
[[nodiscard]] inline const char* ToString(DiagnosticCategory category) noexcept
{
  switch (category)
  {
    case DiagnosticCategory::MalformedInput:
      return "malformed_input";
    case DiagnosticCategory::UnknownSourceConstruct:
      return "unknown_source_construct";
    case DiagnosticCategory::KnownUnsupportedConstruct:
      return "known_unsupported_construct";
    case DiagnosticCategory::UnsupportedRevision:
      return "unsupported_revision";
    case DiagnosticCategory::MissingSemanticMapping:
      return "missing_semantic_mapping";
    case DiagnosticCategory::MissingNativeCapability:
      return "missing_native_capability";
    case DiagnosticCategory::UnresolvedReference:
      return "unresolved_reference";
    case DiagnosticCategory::ResourceExhausted:
      return "resource_exhausted";
    case DiagnosticCategory::InternalDefect:
      return "internal_defect";
  }
  return "internal_defect";
}

/// @brief One source record or byte range used by a native definition.
struct SourceEvidence final
{
  /// @brief Source family token.
  std::string family{};
  /// @brief Source record identity token, not a native identity.
  std::string record{};
  /// @brief Whether a concrete ROM byte range is present.
  bool hasRange{false};
  /// @brief File offset of the source range or zero.
  std::uint64_t offset{0};
  /// @brief Byte length of the source range or zero.
  std::uint64_t size{0};
  /// @brief Optional pointer-table identity token.
  std::string pointerTable{};
  /// @brief Optional compressed-range description token.
  std::string compressedRange{};
};

/// @brief One native definition provenance entry.
struct ProvenanceEntry final
{
  /// @brief Native definition canonical identity.
  std::string nativeID{};
  /// @brief Native content family token.
  std::string nativeFamily{};
  /// @brief Origin classification: source, derived or generated.
  std::string origin{};
  /// @brief Transformation identifier.
  std::string transformation{};
  /// @brief Native semantic component covered by this entry.
  std::string component{};
  /// @brief Evidence classification token.
  std::string evidence{};
  /// @brief Bounded non-payload limitation token or empty.
  std::string limitation{};
  /// @brief Full evidence descriptor; source evidence is present for source origin.
  SourceEvidence source{};
};

/// @brief One structured conversion diagnostic without source payload bytes.
struct DiagnosticEntry final
{
  /// @brief Source family token.
  std::string family{};
  /// @brief Source record identity token.
  std::string record{};
  /// @brief Whether the source range is known.
  bool hasRange{false};
  /// @brief Source byte offset or zero.
  std::uint64_t offset{0};
  /// @brief Source byte length or zero.
  std::uint64_t size{0};
  /// @brief Failure classification token.
  DiagnosticCategory category{DiagnosticCategory::InternalDefect};
  /// @brief Conversion stage token.
  std::string stage{};
  /// @brief Affected native identity or empty.
  std::string nativeID{};
  /// @brief Whether dependent native output was refused.
  bool refused{true};
  /// @brief Non-payload structural detail.
  std::string detail{};
  /// @brief Evidence limitation token or empty.
  std::string limitation{};
};

/// @brief Conversion completeness accounting row for one source family.
struct CoverageRow final
{
  /// @brief Source family token.
  std::string family{};
  /// @brief Discovered source records.
  std::uint64_t discovered{0};
  /// @brief Examined source records.
  std::uint64_t examined{0};
  /// @brief Structurally supported source records.
  std::uint64_t supported{0};
  /// @brief Successfully converted source records.
  std::uint64_t converted{0};
  /// @brief Explicitly refused source records.
  std::uint64_t refused{0};
  /// @brief Known unsupported source records.
  std::uint64_t unsupported{0};
  /// @brief Unexamined source records.
  std::uint64_t unexamined{0};
  /// @brief Native definitions produced from this family.
  std::uint64_t nativeRecords{0};
  /// @brief Native records with complete provenance.
  std::uint64_t provenanceCovered{0};
  /// @brief Native records that passed ordinary native validation.
  std::uint64_t validated{0};
  /// @brief Classification token: supported, partial, refused, deferred or unexamined.
  std::string classification{};
  /// @brief Known semantic limitations token list separated by commas or none.
  std::string limitations{};
};

/// @brief Complete conversion artifact metadata kept beside native content.
struct ConversionReport final
{
  /// @brief Input revision identity hash.
  std::string revisionSHA256{};
  /// @brief Converter version token.
  std::string converterVersion{std::string(ConverterVersion)};
  /// @brief Coverage rows in deterministic family order.
  std::vector<CoverageRow> coverage{};
  /// @brief Provenance entries in deterministic native identity order.
  std::vector<ProvenanceEntry> provenance{};
  /// @brief Structured diagnostics in deterministic order.
  std::vector<DiagnosticEntry> diagnostics{};
  /// @brief Native artifact relative paths and SHA-256 hashes.
  std::vector<std::pair<std::string, std::string>> artifactHashes{};
  /// @brief True when provenance entries were dropped because the configured limit was reached.
  bool provenanceLimitExceeded{false};
  /// @brief True when diagnostics were dropped because the configured limit was reached.
  bool diagnosticsLimitExceeded{false};
};

} // namespace CT::Conversion
