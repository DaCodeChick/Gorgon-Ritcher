#pragma once

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/persistence/compatibility.hpp>
#include <ct/persistence/save_document.hpp>
#include <ct/persistence/storage.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

/// @brief Authoritative campaign persistence integration facade.
namespace CT::Persistence
{

/// @brief Informational engine version recorded in saves; never used as a compatibility rule.
inline constexpr std::string_view PersistenceEngineVersion = "gorgon-ritcher-m9";

/// @brief Options used when constructing the fresh destination campaign session.
struct CampaignLoadOptions final
{
  /// Campaign runtime options including script sources, grants, limits and presentation provider.
  Campaign::CampaignOptions campaignOptions{};
};

/// @brief Captures durable campaign state into a validated save document with envelope evidence.
///
/// Uses the campaign session's authoritative `CapturePersistentState` contract. Active
/// execution state that cannot be faithfully persisted (active event contexts, pending field
/// commands, battle handover, pending transition ticks, unconsumed presentation signals)
/// is refused with the owning diagnostic. Presence of script definitions, terminal event
/// history or a presentation provider is not refused.
/// @param session Source campaign session.
/// @param resolvedContent Selected immutable resolved content bound to the session.
/// @param catalog Validated package catalog containing selected packages.
/// @param sections Namespaced sections to persist; active sections are validated against
/// destination schemas and ownership, inactive sections are retained.
/// @param out Receives the validated save document only on success; unchanged on error.
/// @param limits Bounds.
/// @return Status::Ok(); session capture statuses, validation/`save.missing_profile`,
/// `save.ambiguous_profile`, `save.invalid_section_payload`, namespace ownership/schema
/// errors or resource limits.
[[nodiscard]] Core::Status CaptureCampaignSave(const Campaign::CampaignSession& session,
                                               const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                                               const Content::PackageCatalog& catalog,
                                               const std::vector<NamespaceSection>& sections, SaveDocument& out,
                                               const SaveLimits& limits = {});

/// @brief Evaluates compatibility, migrates transactionally on an isolated candidate, restores
/// a fresh authoritative campaign session and returns validated namespaced sections.
///
/// A failed load leaves `outSession` and `outSections` unchanged and never mutates the source
/// document. The destination session is validated and restored before outputs are assigned;
/// initialization side effects do not overwrite restored semantic state. Earlier entity handles
/// become stale through the existing simulation restore epoch.
/// @param source Defensively parsed source save document.
/// @param resolvedContent Selected immutable resolved content bound to the fresh session.
/// @param catalog Validated destination package catalog.
/// @param outSession Receives the restored fresh session only on success; unchanged otherwise.
/// @param outSections Receives prepared namespaced sections only on success; unchanged otherwise.
/// @param outReport Receives the compatibility report including destination validation failures.
/// @param options Options used to construct the fresh campaign session.
/// @param limits Bounds.
/// @return Status::Ok(); compatibility refusals, migration statuses, destination session
/// validation/restore statuses or resource limits.
[[nodiscard]] Core::Status LoadCampaignSave(const SaveDocument& source,
                                            const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                                            const Content::PackageCatalog& catalog,
                                            std::unique_ptr<Campaign::CampaignSession>& outSession,
                                            std::vector<NamespaceSection>& outSections, CompatibilityReport& outReport,
                                            const CampaignLoadOptions& options = {}, const SaveLimits& limits = {});

/// @brief Captures and publishes a campaign save to a slot using safe generation publication.
/// @param root Trusted save root path.
/// @param slot Validated save slot token.
/// @param session Source campaign session.
/// @param resolvedContent Selected resolved content bound to the session.
/// @param catalog Validated package catalog.
/// @param sections Namespaced sections to persist.
/// @param outGeneration Receives the published generation only on success; unchanged otherwise.
/// @param options Limits and optional storage fault injector.
/// @return Status::Ok(); capture statuses or storage publication statuses.
[[nodiscard]] Core::Status SaveCampaignToSlot(const std::filesystem::path& root, std::string_view slot,
                                              const Campaign::CampaignSession& session,
                                              const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                                              const Content::PackageCatalog& catalog,
                                              const std::vector<NamespaceSection>& sections,
                                              std::uint64_t& outGeneration, const StorageOptions& options = {});

/// @brief Loads a slot save, evaluates compatibility/migration and restores a fresh campaign.
/// @param root Trusted save root path.
/// @param campaignID Expected campaign identity; mismatch is refused.
/// @param slot Validated save slot token.
/// @param resolvedContent Selected resolved content bound to the fresh session.
/// @param catalog Validated destination package catalog.
/// @param outSession Receives the restored fresh session only on success; unchanged otherwise.
/// @param outSections Receives prepared namespaced sections only on success; unchanged otherwise.
/// @param outReport Receives the compatibility report.
/// @param loadOptions Options used to construct the fresh campaign session.
/// @param storageOptions Limits and optional storage fault injector for reading.
/// @return Status::Ok(); storage/load statuses, compatibility refusals or restore statuses.
[[nodiscard]] Core::Status
LoadCampaignFromSlot(const std::filesystem::path& root, const Content::ContentID& campaignID, std::string_view slot,
                     const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                     const Content::PackageCatalog& catalog, std::unique_ptr<Campaign::CampaignSession>& outSession,
                     std::vector<NamespaceSection>& outSections, CompatibilityReport& outReport,
                     const CampaignLoadOptions& loadOptions = {}, const StorageOptions& storageOptions = {});

} // namespace CT::Persistence
