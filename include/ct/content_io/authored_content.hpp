#pragma once

#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/status.hpp>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/// @brief Filesystem ingestion, parsing and canonical serialization for editable authored
/// content packages.
namespace CT::ContentIO
{

/// @brief Configurable safety and resource limits for authored content text and
/// directory ingestion.
///
/// Defaults bound allocation and work for untrusted content without deriving limits from
/// any particular hardware platform. Callers may tighten or raise them explicitly.
struct AuthoredContentLimits final
{
  /// Maximum accepted size of one authored package text file in bytes.
  std::size_t maxFileBytes{256u * 1024u};
  /// Maximum accepted byte length of one logical line after CR removal.
  std::size_t maxLineLength{1024};
  /// Maximum number of `.ctpkg` files loaded from one campaign root directory.
  std::size_t maxFiles{128};
  /// Maximum subdirectory depth below the selected root directory.
  std::size_t maxDirectoryDepth{4};
  /// Maximum nested block depth during parsing (definition/operation plus transition).
  std::size_t maxBlockDepth{4};
  /// Maximum accepted size of one referenced Luau source file in bytes.
  std::size_t maxSourceBytes{64u * 1024u};
  /// Maximum number of referenced Luau source files loaded for one ingestion.
  std::size_t maxSourceFiles{64};
  /// Content-level limits applied to parsed package validation.
  CT::Content::ContentLimits contentLimits{};
};

/// @brief One successfully parsed authored package together with its logical source id.
struct AuthoredContentFile final
{
  /// Safe relative forward-slash logical source identifier within the ingested root.
  std::string relativePath{};
  /// Validated logical package parsed from the file.
  CT::Content::ContentPackage package{};

  friend bool operator==(const AuthoredContentFile&, const AuthoredContentFile&) = default;
};

/// @brief One validated Luau source file referenced by a declared script definition.
using ScriptSourceFile = CT::Content::ScriptSource;

/// @brief Deterministically ingested authored packages and their logical catalog.
struct AuthoredContentSet final
{
  /// Parsed files sorted by `relativePath`.
  std::vector<AuthoredContentFile> files{};
  /// Validated logical catalog containing all parsed packages.
  CT::Content::PackageCatalog catalog{};
  /// Validated Luau sources referenced by parsed script definitions, sorted by path.
  std::vector<ScriptSourceFile> scriptSources{};
};

/// @brief Parses one authored package text as `ct-authored-content-v1`.
///
/// Parsing is deterministic and performs strict UTF-8/control validation, line-size and
/// block-depth checks, unknown-field and duplicate-field rejection, strict integer
/// parsing, family-specific payload parsing, semantic normalization (canonical ordering
/// of unordered collections; effect order is preserved) and logical package validation.
/// Unknown families and unknown constructs are rejected; there is no opaque-payload
/// fallback. No filesystem access is performed.
///
/// @param text Complete package text. CRLF line endings are accepted and normalized.
/// @param sourceID Logical source identifier reported in diagnostics.
/// @param out Receives the normalized validated package only on success; unchanged on
/// error.
/// @param limits Safety and content validation limits.
/// @return Status::Ok(); malformed_input/`content_io.invalid_format`,
/// `content_io.invalid_text`, `content_io.invalid_field`, `content_io.missing_field`,
/// `content_io.duplicate_field`, `content_io.unknown_construct`,
/// `content_io.unsupported_operation`; resource_exhausted/`content_io.limit_exceeded`;
/// validation/`content_io.invalid_content` or contextualized content validation codes.
[[nodiscard]] Core::Status ParsePackageText(std::string_view text, std::string_view sourceID,
                                            CT::Content::ContentPackage& out, const AuthoredContentLimits& limits = {});

/// @brief Serializes one logical package as canonical `ct-authored-content-v1` text.
///
/// Output is deterministic: package fields, namespaces, dependencies, definitions,
/// operations, campaign roots/initial entries/transitions and conjunction conditions are
/// emitted in canonical sorted order while ordered effect sequences keep authored order.
/// Labels, descriptions and other text fields use restricted double-quoted escaping.
/// Parsing canonical output yields a package equal to the normalized input package.
///
/// @param package Logical package to serialize; must satisfy `ValidatePackage` with
/// default content limits.
/// @param out Receives canonical text only on success; unchanged on error.
/// @return Status::Ok(); validation status from `ValidatePackage` for an invalid package.
/// Allocation failure propagates.
[[nodiscard]] Core::Status SerializePackageCanonical(const CT::Content::ContentPackage& package, std::string& out);

/// @brief Ingests all `.ctpkg` files below a campaign root directory deterministically.
///
/// The root directory is selected by the caller and is the trusted filesystem boundary;
/// content inside it is treated as untrusted. The traversal does not follow symbolic
/// links and rejects symbolic links, unsafe path components, non-regular unsupported
/// entries, oversized files, excessive file count/depth/line length and malformed text.
/// Directory enumeration order is normalized by sorting; files are parsed in sorted
/// relative-path order. Other regular files without the `.ctpkg` extension are ignored.
/// Referenced `.luau` sources declared by parsed `script.definition` entries are loaded
/// separately with component-wise symlink rejection, root containment, regular-file,
/// configured byte/count limits and UTF-8 validation; unreferenced `.luau` files are
/// never loaded. The result is published only after every package parses and validates,
/// every declared source loads and validates, and all packages are inserted into the
/// catalog without duplication.
///
/// @note Checks are not a defense against concurrent filesystem mutation between
/// validation and reading (TOCTOU). No archive extraction, package installation,
/// network access or remote repository is involved.
/// @param root Campaign root directory.
/// @param out Receives the complete set and catalog only on success; unchanged on error.
/// @param limits Safety and content validation limits.
/// @return Status::Ok(); validation/`content_io.invalid_root`,
/// `content_io.symlink_rejected`, `content_io.unsafe_path`, `content_io.io_error`,
/// `content_io.invalid_source`, `content_io.missing_source`, `content.duplicate_package`;
/// resource_exhausted/`content_io.limit_exceeded`; parse statuses from
/// `ParsePackageText`.
[[nodiscard]] Core::Status IngestAuthoredContentDirectory(const std::filesystem::path& root, AuthoredContentSet& out,
                                                          const AuthoredContentLimits& limits = {});

/// @brief Resolves the content profile declared by an authored campaign definition.
///
/// Locates the unique base `campaign.definition` with identity `campaignID` in the
/// catalog, constructs its declared `ContentProfile` from `profileName` and
/// `rootPackages`, and resolves it through the deterministic content resolver. The
/// resolved content is published only when the campaign definition remains active, is a
/// `campaign.definition`, and its resolved profile name still matches the profile used.
///
/// @param catalog Validated logical package catalog.
/// @param campaignID Campaign definition identity (`campaign.definition` family).
/// @param out Receives immutable resolved content only on success; unchanged on error.
/// @param options Resolution validation options and limits.
/// @return Status::Ok(); validation/`content.invalid_identity`,
/// `content.missing_campaign`, `content.ambiguous_campaign`,
/// `content.campaign_unavailable`, `content.campaign_profile_mismatch`, resolution
/// statuses from `ResolveContent`.
[[nodiscard]] Core::Status ResolveAuthoredCampaign(const CT::Content::PackageCatalog& catalog,
                                                   const CT::Content::ContentID& campaignID,
                                                   std::shared_ptr<const CT::Content::ResolvedContent>& out,
                                                   const CT::Content::ResolutionOptions& options = {});

} // namespace CT::ContentIO
