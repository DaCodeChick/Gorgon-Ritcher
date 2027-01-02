#pragma once

#include "conversion_types.hpp"

#include <ct/core/status.hpp>

#include <set>
#include <string>
#include <string_view>

/// @brief Deterministic provenance, coverage, diagnostic serialization and validation.
namespace CT::Conversion
{

/// @brief Serializes provenance, coverage and diagnostic artifacts deterministically.
[[nodiscard]] Core::Status SerializeProvenance(const ConversionReport& report, std::string& out);
/// @brief Serializes family coverage rows deterministically.
[[nodiscard]] Core::Status SerializeCoverage(const ConversionReport& report, std::string& out);
/// @brief Serializes structured diagnostics deterministically.
[[nodiscard]] Core::Status SerializeDiagnostics(const ConversionReport& report, std::string& out);

/// @brief Parses and structurally validates a provenance artifact.
[[nodiscard]] Core::Status ParseProvenance(std::string_view text, ConversionLimits limits, ConversionReport& out);
/// @brief Parses and structurally validates a coverage artifact.
[[nodiscard]] Core::Status ParseCoverage(std::string_view text, ConversionLimits limits, ConversionReport& out);
/// @brief Parses and structurally validates a diagnostic artifact.
[[nodiscard]] Core::Status ParseDiagnostics(std::string_view text, ConversionLimits limits, ConversionReport& out);

/// @brief Validates provenance completeness against resolved native identities and coverage.
[[nodiscard]] Core::Status ValidateProvenanceCoverage(const ConversionReport& report,
                                                      const std::set<std::string>& nativeIDs, ConversionLimits limits);

} // namespace CT::Conversion
