#include "test_file_support.hpp"
#include "test_m3_common.hpp"

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/campaign_definition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content_io/authored_content.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using TestSupport::CopyTree;
using TestSupport::ReadText;
using TestSupport::ReplaceOnce;
using TestSupport::TemporaryDirectory;
using TestSupport::WriteText;

namespace
{

using CT::Campaign::CampaignLifecycle;
using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignSession;
using CT::Content::CampaignDefinition;
using CT::Content::CampaignOutcomeDefinition;
using CT::Content::CampaignStageDefinition;
using CT::Content::ContentID;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::PackageCatalog;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;

constexpr std::string_view BaseCampaign = "aurora.expedition:campaign.definition/aurora_expedition";
constexpr std::string_view StormCampaign = "aurora.stormwatch:campaign.definition/storm_watch";

std::filesystem::path DemoRoot()
{
  return std::filesystem::path(CT_M4_CAMPAIGN_ROOT);
}

Status LoadCampaign(const std::filesystem::path& root, std::string_view campaignText,
                    std::shared_ptr<const ResolvedContent>& out)
{
  CT::ContentIO::AuthoredContentSet set;
  Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set);
  if (!status)
    return status;
  ContentID campaignID;
  status = ContentID::Parse(campaignText, campaignID);
  if (!status)
    return status;
  return CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, out);
}

bool TestDemoIngestionAndCanonicalRoundtrip()
{
  CT::ContentIO::AuthoredContentSet set;
  TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(DemoRoot(), set));
  TEST_CHECK(set.files.size() == 2u);
  TEST_CHECK(set.files[0].relativePath == "base.ctpkg");
  TEST_CHECK(set.files[1].relativePath == "storm_watch.ctpkg");
  TEST_CHECK(set.catalog.Packages().size() == 2u);

  for (const CT::ContentIO::AuthoredContentFile& file : set.files)
  {
    std::string canonical;
    TEST_OK(CT::ContentIO::SerializePackageCanonical(file.package, canonical));
    TEST_CHECK(canonical.starts_with("format ct-authored-content-v1\n"));
    ContentPackage reparsed;
    TEST_OK(CT::ContentIO::ParsePackageText(canonical, "canonical.ctpkg", reparsed));
    TEST_CHECK(reparsed == file.package);
    std::string canonicalAgain;
    TEST_OK(CT::ContentIO::SerializePackageCanonical(reparsed, canonicalAgain));
    TEST_CHECK(canonicalAgain == canonical);

    std::string crlf = canonical;
    std::string crlfText;
    crlfText.reserve(crlf.size() + 64u);
    for (const char character : crlf)
    {
      if (character == '\n')
        crlfText.push_back('\r');
      crlfText.push_back(character);
    }
    ContentPackage crlfPackage;
    TEST_OK(CT::ContentIO::ParsePackageText(crlfText, "crlf.ctpkg", crlfPackage));
    TEST_CHECK(crlfPackage == file.package);
  }
  return true;
}

bool TestParseRejectionsAndLimits()
{
  const std::string baseText = ReadText(DemoRoot() / "base.ctpkg");
  TEST_CHECK(!baseText.empty());

  ContentPackage out;
  TEST_ERROR(
    CT::ContentIO::ParsePackageText("not-a-format\n", "bad.ctpkg", out, CT::ContentIO::AuthoredContentLimits{}),
    ErrorCategory::MalformedInput, "content_io.invalid_format");
  TEST_ERROR(CT::ContentIO::ParsePackageText("format ct-authored-content-v1\npackage a\npackage b\n", "bad.ctpkg", out,
                                             CT::ContentIO::AuthoredContentLimits{}),
             ErrorCategory::MalformedInput, "content_io.duplicate_field");
  TEST_ERROR(CT::ContentIO::ParsePackageText("format ct-authored-content-v1\nunknown x\n", "bad.ctpkg", out,
                                             CT::ContentIO::AuthoredContentLimits{}),
             ErrorCategory::MalformedInput, "content_io.unknown_construct");
  TEST_ERROR(CT::ContentIO::ParsePackageText(std::string("format ct-authored-content-v1\n# bad \xFF\xFE\n"),
                                             "bad.ctpkg", out, CT::ContentIO::AuthoredContentLimits{}),
             ErrorCategory::MalformedInput, "content_io.invalid_text");
  TEST_ERROR(CT::ContentIO::ParsePackageText("format ct-authored-content-v1\n# control \x01\n", "bad.ctpkg", out,
                                             CT::ContentIO::AuthoredContentLimits{}),
             ErrorCategory::MalformedInput, "content_io.invalid_text");

  std::string unknownStageField = baseText;
  const std::string needle = "  label \"Tidal shore\"";
  const std::size_t position = unknownStageField.find(needle);
  TEST_CHECK(position != std::string::npos);
  unknownStageField.insert(position, "  mystery value\n");
  TEST_ERROR(
    CT::ContentIO::ParsePackageText(unknownStageField, "bad.ctpkg", out, CT::ContentIO::AuthoredContentLimits{}),
    ErrorCategory::MalformedInput, "content_io.unknown_construct");

  std::string unknownCondition = baseText;
  const std::size_t conditionPosition = unknownCondition.find("condition flag_equals");
  TEST_CHECK(conditionPosition != std::string::npos);
  unknownCondition.replace(conditionPosition, std::string("condition flag_equals").size(), "condition flag_magic");
  TEST_ERROR(
    CT::ContentIO::ParsePackageText(unknownCondition, "bad.ctpkg", out, CT::ContentIO::AuthoredContentLimits{}),
    ErrorCategory::MalformedInput, "content_io.unknown_construct");

  CT::ContentIO::AuthoredContentLimits tinyLine;
  tinyLine.maxLineLength = 8;
  TEST_ERROR(CT::ContentIO::ParsePackageText(baseText, "base.ctpkg", out, tinyLine), ErrorCategory::ResourceExhausted,
             "content_io.limit_exceeded");

  CT::ContentIO::AuthoredContentLimits tinyDepth;
  tinyDepth.maxBlockDepth = 1;
  TEST_CHECK(!CT::ContentIO::ParsePackageText(baseText, "base.ctpkg", out, tinyDepth));
  TEST_CHECK(out.id.Valid() == false);
  return true;
}

bool TestResolutionCompositionAndProvenance()
{
  std::shared_ptr<const ResolvedContent> base;
  std::shared_ptr<const ResolvedContent> variant;
  TEST_OK(LoadCampaign(DemoRoot(), BaseCampaign, base));
  TEST_OK(LoadCampaign(DemoRoot(), StormCampaign, variant));
  TEST_CHECK(base->Revision() != variant->Revision());
  TEST_CHECK(base->ProfileName() == "aurora_expedition");
  TEST_CHECK(variant->ProfileName() == "aurora_expedition");
  TEST_CHECK(base->Packages().size() == 1u);
  TEST_CHECK(variant->Packages().size() == 2u);

  ContentID forkID;
  ContentID climbID;
  ContentID fordID;
  ContentID shelterID;
  ContentID riverOutcomeID;
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.stage/fork", forkID));
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.stage/summit_ridge", climbID));
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.stage/river_bank", fordID));
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.outcome/river_passage", riverOutcomeID));
  TEST_OK(ContentID::Parse("aurora.stormwatch:campaign.outcome/storm_shelter", shelterID));

  const auto* baseForkDefinition = base->Find(forkID);
  const auto* variantForkDefinition = variant->Find(forkID);
  TEST_CHECK(baseForkDefinition != nullptr);
  TEST_CHECK(variantForkDefinition != nullptr);
  const auto* baseFork = std::get_if<CampaignStageDefinition>(baseForkDefinition);
  const auto* variantFork = std::get_if<CampaignStageDefinition>(variantForkDefinition);
  TEST_CHECK(baseFork != nullptr);
  TEST_CHECK(variantFork != nullptr);
  TEST_CHECK(baseFork->transitions.size() == 2u);
  TEST_CHECK(variantFork->transitions.size() == 3u);
  bool baseHasShelter = false;
  bool variantHasShelter = false;
  for (const auto& transition : baseFork->transitions)
    baseHasShelter = baseHasShelter || transition.input == "shelter";
  for (const auto& transition : variantFork->transitions)
    variantHasShelter = variantHasShelter || transition.input == "shelter";
  TEST_CHECK(!baseHasShelter);
  TEST_CHECK(variantHasShelter);

  const auto* baseOutcomeDefinition = base->Find(riverOutcomeID);
  const auto* variantOutcomeDefinition = variant->Find(riverOutcomeID);
  TEST_CHECK(baseOutcomeDefinition != nullptr);
  TEST_CHECK(variantOutcomeDefinition != nullptr);
  const auto* baseOutcome = std::get_if<CampaignOutcomeDefinition>(baseOutcomeDefinition);
  const auto* variantOutcome = std::get_if<CampaignOutcomeDefinition>(variantOutcomeDefinition);
  TEST_CHECK(baseOutcome != nullptr);
  TEST_CHECK(variantOutcome != nullptr);
  TEST_CHECK(baseOutcome->success);
  TEST_CHECK(!variantOutcome->success);
  TEST_CHECK(baseOutcome->label != variantOutcome->label);
  TEST_CHECK(variant->Find(shelterID) != nullptr);
  TEST_CHECK(base->Find(shelterID) == nullptr);

  const auto* variantProvenance = variant->Provenance(riverOutcomeID);
  TEST_CHECK(variantProvenance != nullptr);
  TEST_CHECK(variantProvenance->history.size() == 2u);
  TEST_CHECK(variantProvenance->history[0].contributor.Value() == "aurora_team");
  TEST_CHECK(variantProvenance->history[0].operation == CT::Content::CompositionHistoryOperation::Add);
  TEST_CHECK(variantProvenance->history[1].contributor.Value() == "storm_author");
  TEST_CHECK(variantProvenance->history[1].operation == CT::Content::CompositionHistoryOperation::Replace);
  TEST_CHECK(variantProvenance->history[1].package.Value() == "aurora_storm_watch");
  return true;
}

bool TestOverlayCompositionAndConflict()
{
  const std::string baseText = ReadText(DemoRoot() / "base.ctpkg");
  const std::string overlayText = R"(
format ct-authored-content-v1
package aurora_patch
version 1.0.0
contributor patch_author
namespace aurora.patch
dependency aurora_expedition =1.0.0

operation aurora.expedition:campaign.stage/fork overlay
  label "Renamed fork"
end

operation aurora.expedition:campaign.outcome/river_passage overlay
  success false
end
)";
  ContentPackage basePackage;
  TEST_OK(CT::ContentIO::ParsePackageText(baseText, "base.ctpkg", basePackage));
  ContentPackage patchPackage;
  TEST_OK(CT::ContentIO::ParsePackageText(overlayText, "patch.ctpkg", patchPackage));
  PackageCatalog catalog;
  TEST_OK(catalog.Add(basePackage));
  TEST_OK(catalog.Add(patchPackage));

  ContentProfile profile;
  profile.name = "aurora_expedition";
  CT::Content::PackageID baseID;
  TEST_OK(CT::Content::ParsePackageID("aurora_expedition", baseID));
  CT::Content::PackageID patchID;
  TEST_OK(CT::Content::ParsePackageID("aurora_patch", patchID));
  profile.packages = {baseID, patchID};
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(CT::Content::ResolveContent(catalog, profile, resolved));
  ContentID forkID;
  ContentID outcomeID;
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.stage/fork", forkID));
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.outcome/river_passage", outcomeID));
  const auto* fork = std::get_if<CampaignStageDefinition>(resolved->Find(forkID));
  const auto* outcome = std::get_if<CampaignOutcomeDefinition>(resolved->Find(outcomeID));
  TEST_CHECK(fork != nullptr);
  TEST_CHECK(outcome != nullptr);
  TEST_CHECK(fork->label == "Renamed fork");
  TEST_CHECK(!outcome->success);
  const auto* provenance = resolved->Provenance(outcomeID);
  TEST_CHECK(provenance != nullptr);
  TEST_CHECK(provenance->history.size() == 2u);
  TEST_CHECK(provenance->history[1].contributor.Value() == "patch_author");
  TEST_CHECK(provenance->history[1].operation == CT::Content::CompositionHistoryOperation::Overlay);

  const std::string conflictAText = R"(
format ct-authored-content-v1
package conflict_a
version 1.0.0
contributor author_a
namespace aurora.conflicta
dependency aurora_expedition =1.0.0

operation aurora.expedition:campaign.outcome/river_passage replace
  label "Conflict A"
  success false
end
)";
  const std::string conflictBText = R"(
format ct-authored-content-v1
package conflict_b
version 1.0.0
contributor author_b
namespace aurora.conflictb
dependency aurora_expedition =1.0.0

operation aurora.expedition:campaign.outcome/river_passage replace
  label "Conflict B"
  success true
end
)";
  PackageCatalog conflictCatalog;
  TEST_OK(conflictCatalog.Add(basePackage));
  ContentPackage conflictA;
  ContentPackage conflictB;
  TEST_OK(CT::ContentIO::ParsePackageText(conflictAText, "a.ctpkg", conflictA));
  TEST_OK(CT::ContentIO::ParsePackageText(conflictBText, "b.ctpkg", conflictB));
  TEST_OK(conflictCatalog.Add(conflictA));
  TEST_OK(conflictCatalog.Add(conflictB));
  ContentProfile conflictProfile;
  conflictProfile.name = "aurora_expedition";
  CT::Content::PackageID conflictAID;
  CT::Content::PackageID conflictBID;
  TEST_OK(CT::Content::ParsePackageID("conflict_a", conflictAID));
  TEST_OK(CT::Content::ParsePackageID("conflict_b", conflictBID));
  conflictProfile.packages = {baseID, conflictAID, conflictBID};
  std::shared_ptr<const ResolvedContent> conflictResolved;
  TEST_ERROR(CT::Content::ResolveContent(conflictCatalog, conflictProfile, conflictResolved), ErrorCategory::Validation,
             "content.composition_conflict");
  TEST_CHECK(conflictResolved == nullptr);
  return true;
}

bool TestContentEditWithoutRecompile()
{
  const std::string originalText = ReadText(DemoRoot() / "base.ctpkg");
  TEST_CHECK(!originalText.empty());

  std::string weakened = originalText;
  const std::string effectNeedle = "effect counter_add aurora.expedition:campaign.counter/supplies 3";
  const std::size_t effectPosition = weakened.find(effectNeedle);
  TEST_CHECK(effectPosition != std::string::npos);
  weakened.replace(effectPosition, effectNeedle.size(),
                   "effect counter_add aurora.expedition:campaign.counter/supplies 1");

  ContentPackage weakenedPackage;
  TEST_OK(CT::ContentIO::ParsePackageText(weakened, "weakened.ctpkg", weakenedPackage));
  PackageCatalog weakenedCatalog;
  TEST_OK(weakenedCatalog.Add(weakenedPackage));
  ContentID campaignID;
  TEST_OK(ContentID::Parse(BaseCampaign, campaignID));
  std::shared_ptr<const ResolvedContent> weakenedContent;
  TEST_OK(CT::ContentIO::ResolveAuthoredCampaign(weakenedCatalog, campaignID, weakenedContent));
  std::unique_ptr<CampaignSession> weakenedSession;
  TEST_OK(CampaignSession::Create(weakenedContent, campaignID, 42, weakenedSession));
  TEST_OK(weakenedSession->SubmitInput("scout_tide"));
  TEST_OK(weakenedSession->SubmitInput("gather"));
  TEST_CHECK(weakenedSession->CurrentStage().Canonical() == "aurora.expedition:campaign.stage/trailhead");
  const std::uint64_t fingerprintBefore = weakenedSession->SemanticFingerprint();
  TEST_ERROR(weakenedSession->SubmitInput("prepare"), ErrorCategory::Refused, "campaign.condition_unmet");
  TEST_CHECK(weakenedSession->SemanticFingerprint() == fingerprintBefore);
  TEST_CHECK(weakenedSession->TransitionCount() == 2u);

  std::string raised = originalText;
  const std::string bootstrapNeedle = "initial_counter aurora.expedition:campaign.counter/supplies 1";
  const std::size_t bootstrapPosition = raised.find(bootstrapNeedle);
  TEST_CHECK(bootstrapPosition != std::string::npos);
  raised.replace(bootstrapPosition, bootstrapNeedle.size(),
                 "initial_counter aurora.expedition:campaign.counter/supplies 4");
  ContentPackage raisedPackage;
  TEST_OK(CT::ContentIO::ParsePackageText(raised, "raised.ctpkg", raisedPackage));
  PackageCatalog raisedCatalog;
  TEST_OK(raisedCatalog.Add(raisedPackage));
  std::shared_ptr<const ResolvedContent> raisedContent;
  TEST_OK(CT::ContentIO::ResolveAuthoredCampaign(raisedCatalog, campaignID, raisedContent));
  TEST_CHECK(raisedContent->Revision() != weakenedContent->Revision());
  std::unique_ptr<CampaignSession> raisedSession;
  TEST_OK(CampaignSession::Create(raisedContent, campaignID, 42, raisedSession));
  TEST_OK(raisedSession->SubmitInput("scout_tide"));
  TEST_OK(raisedSession->SubmitInput("gather"));
  TEST_CHECK(raisedSession->CurrentStage().Canonical() == "aurora.expedition:campaign.stage/trailhead");
  TEST_OK(raisedSession->SubmitInput("prepare"));
  TEST_CHECK(raisedSession->CurrentStage().Canonical() == "aurora.expedition:campaign.stage/fork");
  TEST_CHECK(raisedSession->Lifecycle() == CampaignLifecycle::Active);
  return true;
}

bool TestInvalidResolvedDefinitionsAndPathIndependence()
{
  std::shared_ptr<const ResolvedContent> repoBase;
  TEST_OK(LoadCampaign(DemoRoot(), BaseCampaign, repoBase));

  TemporaryDirectory copied("ct_m4_authored", "path_copy");
  std::error_code ec;
  std::filesystem::copy_file(DemoRoot() / "base.ctpkg", copied.path / "base.ctpkg",
                             std::filesystem::copy_options::overwrite_existing, ec);
  TEST_CHECK(!ec);
  std::filesystem::copy_file(DemoRoot() / "storm_watch.ctpkg", copied.path / "storm_watch.ctpkg",
                             std::filesystem::copy_options::overwrite_existing, ec);
  TEST_CHECK(!ec);
  std::shared_ptr<const ResolvedContent> copiedBase;
  std::shared_ptr<const ResolvedContent> copiedVariant;
  TEST_OK(LoadCampaign(copied.path, BaseCampaign, copiedBase));
  TEST_OK(LoadCampaign(copied.path, StormCampaign, copiedVariant));
  TEST_CHECK(copiedBase->Revision() == repoBase->Revision());
  TEST_CHECK(copiedBase->SemanticFingerprint() == repoBase->SemanticFingerprint());

  ContentID baseID;
  TEST_OK(ContentID::Parse(BaseCampaign, baseID));
  std::shared_ptr<const ResolvedContent> copiedVariantAgain;
  TEST_OK(LoadCampaign(copied.path, StormCampaign, copiedVariantAgain));
  TEST_CHECK(copiedVariantAgain->Revision() == copiedVariant->Revision());

  const std::string baseText = ReadText(DemoRoot() / "base.ctpkg");
  std::string missingTarget = baseText;
  const std::string targetNeedle = "target aurora.expedition:campaign.stage/trailhead";
  const std::size_t targetPosition = missingTarget.find(targetNeedle);
  TEST_CHECK(targetPosition != std::string::npos);
  missingTarget.replace(targetPosition, targetNeedle.size(), "target aurora.expedition:campaign.stage/nowhere");
  ContentPackage missingPackage;
  TEST_OK(CT::ContentIO::ParsePackageText(missingTarget, "missing.ctpkg", missingPackage));
  PackageCatalog missingCatalog;
  TEST_OK(missingCatalog.Add(missingPackage));
  std::shared_ptr<const ResolvedContent> missingContent;
  const Status missingStatus = CT::ContentIO::ResolveAuthoredCampaign(missingCatalog, baseID, missingContent);
  TEST_CHECK(!missingStatus);
  TEST_CHECK(missingContent == nullptr);
  TEST_CHECK(missingStatus.Diagnostics().front().code.starts_with("content."));

  std::string outOfRange = baseText;
  const std::string initialNeedle = "initial_counter aurora.expedition:campaign.counter/supplies 1";
  const std::size_t initialPosition = outOfRange.find(initialNeedle);
  TEST_CHECK(initialPosition != std::string::npos);
  outOfRange.replace(initialPosition, initialNeedle.size(),
                     "initial_counter aurora.expedition:campaign.counter/supplies 99");
  ContentPackage rangePackage;
  const Status parseStatus = CT::ContentIO::ParsePackageText(outOfRange, "range.ctpkg", rangePackage);
  if (parseStatus)
  {
    PackageCatalog rangeCatalog;
    TEST_OK(rangeCatalog.Add(rangePackage));
    std::shared_ptr<const ResolvedContent> rangeContent;
    const Status resolveStatus = CT::ContentIO::ResolveAuthoredCampaign(rangeCatalog, baseID, rangeContent);
    TEST_CHECK(!resolveStatus);
    TEST_CHECK(rangeContent == nullptr);
  }
  else
  {
    TEST_CHECK(parseStatus.Diagnostics().front().code.starts_with("content"));
  }

  ContentID missingCampaignID;
  TEST_OK(ContentID::Parse("aurora.expedition:campaign.definition/missing", missingCampaignID));
  CT::ContentIO::AuthoredContentSet set;
  TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(DemoRoot(), set));
  std::shared_ptr<const ResolvedContent> absent;
  TEST_ERROR(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, missingCampaignID, absent), ErrorCategory::Validation,
             "content.missing_campaign");
  TEST_CHECK(absent == nullptr);
  return true;
}

bool TestIngestionSecurityAndLimits()
{
  TemporaryDirectory root("ct_m4_authored", "ingest_security");
  const std::string baseText = ReadText(DemoRoot() / "base.ctpkg");

  WriteText(root.path / "base.ctpkg", baseText);
  WriteText(root.path / "notes.txt", "ignored non-package file");
  CT::ContentIO::AuthoredContentSet set;
  TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(root.path, set));
  TEST_CHECK(set.files.size() == 1u);

  const std::filesystem::path outside = root.path.parent_path() / "ct_m4_outside_package.ctpkg";
  WriteText(outside, baseText);
  std::error_code ec;
  std::filesystem::remove(outside, ec);
  WriteText(outside, baseText);
  ec.clear();
  std::filesystem::create_symlink(outside, root.path / "linked.ctpkg", ec);
  TEST_CHECK(!ec);
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(root.path, set), ErrorCategory::Validation,
             "content_io.symlink_rejected");
  std::filesystem::remove_all(root.path);
  std::filesystem::create_directories(root.path);
  WriteText(root.path / "base.ctpkg", baseText);

  std::filesystem::remove(root.path.parent_path() / "ct_m4_linked_root", ec);
  ec.clear();
  std::filesystem::create_symlink(root.path, root.path.parent_path() / "ct_m4_linked_root", ec);
  if (!ec)
  {
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(root.path.parent_path() / "ct_m4_linked_root", set),
               ErrorCategory::Validation, "content_io.symlink_rejected");
    std::filesystem::remove(root.path.parent_path() / "ct_m4_linked_root", ec);
  }
  std::filesystem::remove(outside, ec);

  CT::ContentIO::AuthoredContentLimits byteLimit;
  byteLimit.maxFileBytes = 16;
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(root.path, set, byteLimit), ErrorCategory::ResourceExhausted,
             "content_io.limit_exceeded");

  CT::ContentIO::AuthoredContentLimits lineLimit;
  lineLimit.maxLineLength = 4;
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(root.path, set, lineLimit), ErrorCategory::ResourceExhausted,
             "content_io.limit_exceeded");

  TemporaryDirectory nested("ct_m4_authored", "ingest_nested");
  std::filesystem::create_directories(nested.path / "a" / "b");
  WriteText(nested.path / "a" / "b" / "base.ctpkg", baseText);
  CT::ContentIO::AuthoredContentLimits depthLimit;
  depthLimit.maxDirectoryDepth = 1;
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(nested.path, set, depthLimit),
             ErrorCategory::ResourceExhausted, "content_io.limit_exceeded");

  TemporaryDirectory duplicates("ct_m4_authored", "ingest_duplicates");
  WriteText(duplicates.path / "one.ctpkg", baseText);
  WriteText(duplicates.path / "two.ctpkg", baseText);
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(duplicates.path, set), ErrorCategory::Validation,
             "content.duplicate_package");
  CT::ContentIO::AuthoredContentLimits fileLimit;
  fileLimit.maxFiles = 1;
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(duplicates.path, set, fileLimit),
             ErrorCategory::ResourceExhausted, "content_io.limit_exceeded");

  TemporaryDirectory malformed("ct_m4_authored", "ingest_malformed");
  WriteText(malformed.path / "bad.ctpkg", "format ct-authored-content-v1\nunknown x\n");
  const Status malformedStatus = CT::ContentIO::IngestAuthoredContentDirectory(malformed.path, set);
  TEST_CHECK(!malformedStatus);
  TEST_CHECK(malformedStatus.Diagnostics().front().code.starts_with("content_io."));

  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(root.path / "missing", set), ErrorCategory::Validation,
             "content_io.io_error");
  TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(root.path / "base.ctpkg", set), ErrorCategory::Validation,
             "content_io.invalid_root");
  return true;
}

} // namespace

int main()
{
  if (!TestDemoIngestionAndCanonicalRoundtrip())
    return 1;
  if (!TestParseRejectionsAndLimits())
    return 1;
  if (!TestResolutionCompositionAndProvenance())
    return 1;
  if (!TestOverlayCompositionAndConflict())
    return 1;
  if (!TestContentEditWithoutRecompile())
    return 1;
  if (!TestInvalidResolvedDefinitionsAndPathIndependence())
    return 1;
  if (!TestIngestionSecurityAndLimits())
    return 1;
  std::println("m4-authored-content: all checks passed");
  return 0;
}
