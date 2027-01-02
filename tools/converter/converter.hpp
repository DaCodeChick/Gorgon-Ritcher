#pragma once

#include "conversion_types.hpp"
#include "ir.hpp"
#include "rom.hpp"

#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>

/// @brief Public offline converter operations shared by the executable and verification.
namespace CT::Conversion
{

/// @brief Complete result of one conversion or validation operation.
struct ConversionOutcome final
{
  /// @brief Input identity record when a source image was examined.
  RevisionIdentification identification{};
  /// @brief Provenance, coverage, diagnostic and artifact-hash metadata.
  ConversionReport report{};
  /// @brief Resolved native campaign content, when validation completed.
  std::shared_ptr<const CT::Content::ResolvedContent> resolvedContent{};
  /// @brief Native definition identities present in the validated package set.
  std::set<std::string> nativeIDs{};
  /// @brief Relative output files written by the operation.
  std::vector<std::string> outputFiles{};
};

/// @brief Reports whether a generated relative output path is safe and portable.
[[nodiscard]] bool IsSafeOutputRelativePath(std::string_view relativePath) noexcept;

/// @brief Extracts supported semantic families from one verified source image.
[[nodiscard]] Core::Status ExtractSemantics(const ROMReader& reader, ConversionLimits limits, SemanticModel& out,
                                            ConversionReport& report);

/// @brief Emits deterministic native package files and provenance from a semantic model.
[[nodiscard]] Core::Status EmitNativeContent(const SemanticModel& model, ConversionLimits limits,
                                             ConversionReport& report, std::map<std::string, std::string>& outFiles);

/// @brief Validates an emitted native content directory without access to a source image.
[[nodiscard]] Core::Status ValidateNativeContentRoot(const std::filesystem::path& root, ConversionLimits limits,
                                                     ConversionOutcome& out);

/// @brief Converts the authorized local image into a staged, validated, published output directory.
[[nodiscard]] Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath,
                                                 const std::filesystem::path& outRoot, bool replaceExisting,
                                                 ConversionLimits limits, ConversionOutcome& out);
/// @brief Converts an image verified against an explicit revision catalog through the same pipeline.
///
/// The command-line converter always uses the production catalog containing the single authorized US
/// revision. This overload exists for independently authored synthetic fixtures and explicit verification.
[[nodiscard]] Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath,
                                                 const std::filesystem::path& outRoot, bool replaceExisting,
                                                 ConversionLimits limits, ConversionOutcome& out,
                                                 std::span<const ROMRevisionSpec> catalog);

} // namespace CT::Conversion
