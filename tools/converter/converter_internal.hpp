#pragma once

#include "conversion_types.hpp"

#include <string>
#include <string_view>

/// @brief Converter-private helpers for report accounting and evidence construction.
namespace CT::Conversion
{

/// @brief Creates a structured error status with moved text fields.
[[nodiscard]] Core::Status Fail(Core::ErrorCategory category, std::string code, std::string message);
/// @brief Creates deterministic initial coverage rows when the report has none.
void InitializeCoverageRows(ConversionReport& report);
/// @brief Finds a coverage row by family token; returns null when absent.
[[nodiscard]] CoverageRow* FindCoverageRow(ConversionReport& report, std::string_view family);
/// @brief Appends a structured diagnostic while respecting the configured count bound.
void AddDiagnostic(ConversionReport& report, ConversionLimits limits, DiagnosticEntry entry);
/// @brief Appends one provenance entry while respecting the configured count bound.
void AddProvenance(ConversionReport& report, ConversionLimits limits, ProvenanceEntry entry);
/// @brief Builds a source-origin provenance entry.
[[nodiscard]] ProvenanceEntry MakeSourceProvenance(std::string nativeID, std::string nativeFamily,
                                                   std::string transformation, std::string component,
                                                   std::string evidence, std::string family, std::string record,
                                                   std::uint64_t offset, std::uint64_t size,
                                                   std::string pointerTable = {}, std::string compressedRange = {},
                                                   std::string limitation = {});
/// @brief Builds a derived-origin provenance entry.
[[nodiscard]] ProvenanceEntry MakeDerivedProvenance(std::string nativeID, std::string nativeFamily,
                                                    std::string transformation, std::string component,
                                                    std::string evidence, std::string family, std::string record,
                                                    std::uint64_t offset, std::uint64_t size,
                                                    std::string pointerTable = {}, std::string compressedRange = {},
                                                    std::string limitation = {});
/// @brief Builds a derived-origin provenance entry without a concrete source byte range.
[[nodiscard]] ProvenanceEntry MakeDerivedUnrangedProvenance(std::string nativeID, std::string nativeFamily,
                                                            std::string transformation, std::string component,
                                                            std::string evidence, std::string family,
                                                            std::string record, std::string limitation = {});
/// @brief Builds a generated-origin provenance entry with no source record or range.
[[nodiscard]] ProvenanceEntry MakeGeneratedProvenance(std::string nativeID, std::string nativeFamily,
                                                      std::string transformation, std::string component,
                                                      std::string evidence, std::string limitation = {});

/// @brief Returns a canonical lower-case hexadecimal token for a 16-bit value.
[[nodiscard]] std::string Hex4(std::uint32_t value);
/// @brief Returns a canonical lower-case hexadecimal token for a 24-bit value.
[[nodiscard]] std::string Hex6(std::uint32_t value);
/// @brief Returns a bounded decimal string.
[[nodiscard]] std::string Number(std::uint64_t value);
/// @brief Returns a decimal string padded with leading zeroes to at least the requested width.
[[nodiscard]] std::string PadNumber(std::uint64_t value, std::size_t width);

} // namespace CT::Conversion
