#pragma once

#include <ct/content/identity.hpp>
#include <ct/content/presentation_definition.hpp>
#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Backend-neutral capability vocabulary and deterministic negotiation.
///
/// Capabilities belong to four explicit categories: core, standardized, optional and
/// content-required tokens outside the built-in catalog. Negotiation evaluates content
/// requirements against a provider declaration, honors only explicitly declared
/// fallbacks and never mutates simulation state.
namespace CT::Presentation
{

/// @brief Semantic category of one logical presentation capability.
enum class CapabilityCategory : std::uint8_t
{
  /// Engine-required baseline logical presentation capability.
  Core,
  /// Standardized logical capability expected from conforming providers.
  Standardized,
  /// Optional modern capability; providers may expose it without changing other layers.
  Optional,
  /// Content-required capability token outside the built-in catalog.
  ContentRequired,
};

/// @brief Returns the canonical lowercase capability category token.
[[nodiscard]] const char* ToString(CapabilityCategory category) noexcept;

/// @brief Built-in capability descriptor with stable token, version and category.
struct CapabilityDescriptor final
{
  /// Lowercase dot-separated capability token.
  std::string token{};
  /// Positive capability version.
  std::uint32_t version{1};
  /// Category reported for this built-in token.
  CapabilityCategory category{CapabilityCategory::Core};

  friend bool operator==(const CapabilityDescriptor&, const CapabilityDescriptor&) = default;
};

/// @brief Returns the built-in capability catalog in canonical token order.
///
/// The catalog is an engine vocabulary, not a universal ceiling. A provider may declare
/// additional `content_required` tokens and content may require them.
[[nodiscard]] const std::vector<CapabilityDescriptor>& BuiltinCapabilities();

/// @brief Looks up a built-in capability descriptor by token.
[[nodiscard]] std::optional<CapabilityDescriptor> FindBuiltinCapability(std::string_view token);

/// @brief Categorizes a capability token; unknown tokens are `content_required`.
[[nodiscard]] CapabilityCategory CategorizeCapability(std::string_view token) noexcept;

/// @brief Validates a lowercase dot-separated capability token.
/// @return Status::Ok(); validation/`presentation.invalid_capability_token` otherwise.
[[nodiscard]] Core::Status ValidateCapabilityToken(std::string_view token);

/// @brief One capability declaration made by a presentation provider.
struct ProviderCapability final
{
  /// Lowercase dot-separated capability token.
  std::string token{};
  /// Highest supported version of this capability; positive.
  std::uint32_t version{1};

  friend bool operator==(const ProviderCapability&, const ProviderCapability&) = default;
};

/// @brief Complete capability declaration of one presentation provider.
struct ProviderDeclaration final
{
  /// Human-readable provider name; bounded and non-empty.
  std::string name{};
  /// Declared capabilities; normalized to sorted unique token order by validation helpers.
  std::vector<ProviderCapability> capabilities{};
};

/// @brief Validates and canonicalizes a provider declaration in place.
/// @return Status::Ok(); validation/`presentation.invalid_provider` for malformed names,
/// tokens or duplicate tokens after sorting.
[[nodiscard]] Core::Status NormalizeAndValidateProvider(ProviderDeclaration& declaration);

/// @brief Deterministic outcome of evaluating one capability requirement.
enum class NegotiationStatus : std::uint8_t
{
  /// Provider supports the required token at a sufficient version.
  Supported,
  /// Provider does not satisfy the requirement and content declared a permitted fallback
  /// that the provider supports.
  Fallback,
  /// Provider does not declare the required token.
  RefusedMissing,
  /// Provider declares the token but below the required minimum version.
  RefusedVersion,
  /// Requirement or fallback declaration is structurally invalid.
  Invalid,
};

/// @brief Returns the canonical lowercase negotiation status token.
[[nodiscard]] const char* ToString(NegotiationStatus status) noexcept;

/// @brief One evaluated requirement with its deterministic result.
struct NegotiationEntry final
{
  /// Original requirement in canonical order.
  Content::PresentationCapabilityRequirement requirement{};
  /// Result status.
  NegotiationStatus status{NegotiationStatus::Supported};
  /// Effective capability token used by the provider; empty when refused or invalid.
  std::string resolvedToken{};
  /// Effective capability version; zero when refused or invalid.
  std::uint32_t resolvedVersion{0};

  friend bool operator==(const NegotiationEntry&, const NegotiationEntry&) = default;
};

/// @brief Deterministic result of negotiating a requirement set against a provider.
struct NegotiationResult final
{
  /// Evaluated entries sorted by capability, version, fallback capability and fallback
  /// version.
  std::vector<NegotiationEntry> entries{};
  /// True when every entry is supported or explicit fallback.
  bool accepted{false};

  friend bool operator==(const NegotiationResult&, const NegotiationResult&) = default;
};

/// @brief Negotiates capability requirements against a normalized provider declaration.
///
/// Requirements are copied, sorted canonically and evaluated in order. A requirement is
/// satisfied when the provider declares the token at version at least the minimum
/// version. When unsatisfied, an explicit fallback token/version declared by the
/// requirement is evaluated the same way. Fallback is never implicit and unsupported
/// requirements are refused without degradation. This function does not mutate external
/// state and has no dependency on simulation time, RNG or provider handles.
[[nodiscard]] NegotiationResult
NegotiateCapabilities(std::vector<Content::PresentationCapabilityRequirement> requirements,
                      const ProviderDeclaration& provider);

/// @brief Returns a canonical text rendering of a negotiation result.
[[nodiscard]] std::string NegotiationText(const NegotiationResult& result);

/// @brief Returns the FNV-1a 64-bit fingerprint of `NegotiationText(result)`.
[[nodiscard]] std::uint64_t NegotiationFingerprint(const NegotiationResult& result);

/// @brief Converts a refused negotiation result into a structured status.
///
/// Returns status/`presentation.capability_unsupported` for a missing token or
/// `presentation.capability_version_unsupported` for an insufficient version, with a
/// diagnostic naming the first refused requirement in canonical order.
[[nodiscard]] Core::Status ValidateNegotiationStatus(const NegotiationResult& result);

} // namespace CT::Presentation
