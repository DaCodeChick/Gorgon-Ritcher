#include <ct/persistence/campaign_persistence.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace CT::Persistence
{
namespace
{

[[nodiscard]] Core::Status ResolveProfileVersion(const Content::ResolvedContent& resolved,
                                                 const Content::PackageCatalog& catalog, const std::string& profileName,
                                                 std::uint32_t& out)
{
  bool found = false;
  out = 0;
  for (const Content::ResolvedPackageRecord& record : resolved.Packages())
  {
    const Content::ContentPackage* package = catalog.Find(record.id);
    if (package == nullptr || !package->persistenceProfile.has_value() ||
        package->persistenceProfile->name != profileName)
      continue;
    if (found && out != package->persistenceProfile->version)
      return Core::Status::Error(Core::ErrorCategory::Validation, "save.ambiguous_profile",
                                 "Selected packages declare conflicting versions for persistence profile '" +
                                   profileName + "'");
    out = package->persistenceProfile->version;
    found = true;
  }
  if (!found || out == 0u)
    return Core::Status::Error(Core::ErrorCategory::Validation, "save.missing_profile",
                               "Selected destination packages declare no persistence profile named '" + profileName +
                                 "'");
  return Core::Status::Ok();
}

void AddReportDiagnostic(CompatibilityReport& report, const SaveLimits& limits, Core::ErrorCategory category,
                         const std::string& code, const std::string& message)
{
  std::size_t used = 0;
  for (const Core::Diagnostic& diagnostic : report.diagnostics)
    used += diagnostic.code.size() + diagnostic.message.size();
  if (used >= limits.maxDiagnosticBytes)
    return;
  std::size_t remaining = limits.maxDiagnosticBytes - used;
  Core::Diagnostic diagnostic;
  diagnostic.category = category;
  diagnostic.code = code.size() <= remaining ? code : code.substr(0, remaining);
  remaining -= diagnostic.code.size();
  diagnostic.message = message.size() <= remaining ? message : message.substr(0, remaining);
  report.diagnostics.push_back(std::move(diagnostic));
}

} // namespace

Core::Status CaptureCampaignSave(const Campaign::CampaignSession& session,
                                 const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                                 const Content::PackageCatalog& catalog, const std::vector<NamespaceSection>& sections,
                                 SaveDocument& out, const SaveLimits& limits)
{
  if (resolvedContent == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "save.missing_content",
                               "Campaign capture requires resolved destination content");
  if (session.ResolvedContent() == nullptr || session.ResolvedContent()->Revision() != resolvedContent->Revision())
    return Core::Status::Error(Core::ErrorCategory::Validation, "save.content_mismatch",
                               "Campaign session resolved content revision does not match capture content");
  const std::string& profileName = resolvedContent->ProfileName();
  std::uint32_t profileVersion = 0;
  if (Core::Status status = ResolveProfileVersion(*resolvedContent, catalog, profileName, profileVersion);
      !status.IsOk())
    return status;

  Campaign::CampaignPersistentState campaign;
  if (Core::Status status = session.CapturePersistentState(campaign); !status.IsOk())
    return status;

  SaveDocument document;
  document.envelope.saveSchemaVersion = SaveSchemaVersion;
  document.envelope.campaignStateSchemaVersion = CampaignStateSchemaVersion;
  document.envelope.engineVersion = std::string(PersistenceEngineVersion);
  document.envelope.campaignID = campaign.campaignID;
  document.envelope.contentRevision = resolvedContent->Revision();
  document.envelope.contentFingerprint = resolvedContent->SemanticFingerprint();
  document.envelope.profileName = profileName;
  document.envelope.profileVersion = profileVersion;
  document.envelope.generation = 0;
  for (const Content::ResolvedPackageRecord& record : resolvedContent->Packages())
    document.envelope.packages.push_back(SavePackageRecord{record.id, record.version});
  std::sort(document.envelope.packages.begin(), document.envelope.packages.end(),
            [](const SavePackageRecord& first, const SavePackageRecord& second) { return first.id < second.id; });
  document.envelope.packages.erase(std::unique(document.envelope.packages.begin(), document.envelope.packages.end(),
                                               [](const SavePackageRecord& first, const SavePackageRecord& second)
                                               { return first.id == second.id; }),
                                   document.envelope.packages.end());

  document.campaign = std::move(campaign);
  document.sections = sections;
  std::sort(document.sections.begin(), document.sections.end(),
            [](const NamespaceSection& first, const NamespaceSection& second)
            { return first.nameSpace < second.nameSpace; });
  if (Core::Status status = ValidateSaveDocument(document, limits); !status.IsOk())
    return status;
  std::vector<Content::ContentReference> references;
  if (Core::Status status = RecomputeRequiredReferences(document.campaign, document.sections, *resolvedContent, catalog,
                                                        references, limits);
      !status.IsOk())
    return status;
  for (const Content::ContentReference& reference : references)
  {
    const ReferenceAvailability availability = CheckResolvedReference(*resolvedContent, reference);
    if (availability == ReferenceAvailability::Missing)
      return Core::Status::Error(Core::ErrorCategory::Validation, "save.missing_definition",
                                 "Required content definition '" + reference.target.Canonical() +
                                   "' is absent from capture content");
    if (availability == ReferenceAvailability::FamilyMismatch)
      return Core::Status::Error(Core::ErrorCategory::Validation, "save.incompatible_family",
                                 "Required content definition '" + reference.target.Canonical() +
                                   "' has a different content family");
  }
  document.envelope.requiredReferences = std::move(references);
  if (Core::Status status = ValidateSaveDocument(document, limits); !status.IsOk())
    return status;
  out = std::move(document);
  return Core::Status::Ok();
}

Core::Status LoadCampaignSave(const SaveDocument& source,
                              const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                              const Content::PackageCatalog& catalog,
                              std::unique_ptr<Campaign::CampaignSession>& outSession,
                              std::vector<NamespaceSection>& outSections, CompatibilityReport& outReport,
                              const CampaignLoadOptions& options, const SaveLimits& limits)
{
  if (resolvedContent == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "save.missing_content",
                               "Campaign load requires resolved destination content");
  CompatibilityReport report;
  SaveDocument candidate;
  if (Core::Status status = PrepareSaveForLoad(source, *resolvedContent, catalog, candidate, report, limits);
      !status.IsOk())
  {
    outReport = std::move(report);
    return status;
  }
  std::unique_ptr<Campaign::CampaignSession> session;
  if (Core::Status status = Campaign::CampaignSession::Create(
        resolvedContent, candidate.campaign.campaignID, candidate.campaign.seed, session, options.campaignOptions);
      !status.IsOk())
  {
    const Core::Diagnostic& diagnostic = status.Diagnostics().front();
    report.disposition = CompatibilityDisposition::InvalidSavedState;
    report.loadable = false;
    AddReportDiagnostic(report, limits, diagnostic.category, "save.destination_session_failed",
                        "Fresh campaign session construction failed: " + diagnostic.message);
    outReport = std::move(report);
    return status;
  }
  if (Core::Status status = session->RestorePersistentState(candidate.campaign); !status.IsOk())
  {
    const Core::Diagnostic& diagnostic = status.Diagnostics().front();
    report.disposition = CompatibilityDisposition::InvalidSavedState;
    report.loadable = false;
    AddReportDiagnostic(report, limits, diagnostic.category, "save.destination_validation_failed",
                        "Destination semantic state validation failed: " + diagnostic.message);
    AddReportDiagnostic(report, limits, diagnostic.category, diagnostic.code, diagnostic.message);
    outReport = std::move(report);
    return status;
  }
  outReport = std::move(report);
  outSession = std::move(session);
  outSections = std::move(candidate.sections);
  return Core::Status::Ok();
}

PublicationResult SaveCampaignToSlot(const std::filesystem::path& root, std::string_view slot,
                                     const Campaign::CampaignSession& session,
                                     const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                                     const Content::PackageCatalog& catalog,
                                     const std::vector<NamespaceSection>& sections, const StorageOptions& options)
{
  SaveDocument document;
  if (Core::Status status = CaptureCampaignSave(session, resolvedContent, catalog, sections, document, options.limits);
      !status.IsOk())
  {
    PublicationResult result;
    result.status = std::move(status);
    return result;
  }
  const Content::ContentID campaignID = document.campaign.campaignID;
  return SaveToSlot(root, campaignID, slot, std::move(document), options);
}

Core::Status LoadCampaignFromSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                  std::string_view slot,
                                  const std::shared_ptr<const Content::ResolvedContent>& resolvedContent,
                                  const Content::PackageCatalog& catalog,
                                  std::unique_ptr<Campaign::CampaignSession>& outSession,
                                  std::vector<NamespaceSection>& outSections, CompatibilityReport& outReport,
                                  const CampaignLoadOptions& loadOptions, const StorageOptions& storageOptions)
{
  SaveDocument source;
  if (Core::Status status = LoadFromSlot(root, campaignID, slot, source, storageOptions); !status.IsOk())
  {
    CompatibilityReport report;
    report.disposition = CompatibilityDisposition::InvalidSavedState;
    report.loadable = false;
    if (!status.Diagnostics().empty())
      AddReportDiagnostic(report, storageOptions.limits, status.Diagnostics().front().category,
                          status.Diagnostics().front().code, status.Diagnostics().front().message);
    outReport = std::move(report);
    return status;
  }
  return LoadCampaignSave(source, resolvedContent, catalog, outSession, outSections, outReport, loadOptions,
                          storageOptions.limits);
}

} // namespace CT::Persistence
