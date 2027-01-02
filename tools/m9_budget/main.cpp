#include "../../tests/test_file_support.hpp"

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/persistence_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/core/status.hpp>
#include <ct/field/field_world.hpp>
#include <ct/persistence/campaign_persistence.hpp>
#include <ct/persistence/compatibility.hpp>
#include <ct/persistence/save_document.hpp>
#include <ct/persistence/storage.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__APPLE__) || defined(__linux__)
#  include <sys/resource.h>
#endif

using TestSupport::TemporaryDirectory;
using TestSupport::WriteText;

namespace
{

using CT::Content::ContentID;
using CT::Content::ContentNamespace;
using CT::Content::ContentReference;
using CT::Core::Status;
using CT::Persistence::NamespaceField;
using CT::Persistence::NamespaceSection;
using CT::Persistence::SaveDocument;
using CT::Persistence::SaveLimits;

using Clock = std::chrono::steady_clock;

double ElapsedMs(Clock::time_point start)
{
  return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

bool Check(const Status& status, std::string_view context)
{
  if (status.IsOk())
    return true;
  const CT::Core::Diagnostic& diagnostic = status.Diagnostics().front();
  std::println(stderr, "m9-budget: {}: {}/{}: {}", context, CT::Core::ToString(diagnostic.category), diagnostic.code,
               diagnostic.message);
  return false;
}

Status LoadContent(const std::filesystem::path& root, std::string_view campaignText,
                   std::shared_ptr<const CT::Content::ResolvedContent>& resolved,
                   CT::ContentIO::AuthoredContentSet& set)
{
  Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set);
  if (!status.IsOk())
    return status;
  ContentID campaign;
  status = ContentID::Parse(campaignText, campaign);
  if (!status.IsOk())
    return status;
  return CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaign, resolved);
}

ContentID ParseOrDie(std::string_view text)
{
  ContentID value;
  if (!ContentID::Parse(text, value))
    std::println(stderr, "m9-budget: invalid fixture content identity {}", text);
  return value;
}

NamespaceSection TextSection(std::string_view namespaceText, std::string_view ownerText, std::size_t fieldCount,
                             std::size_t textBytes)
{
  NamespaceSection section;
  (void)CT::Content::ParseContentNamespace(namespaceText, section.nameSpace);
  (void)CT::Content::ParsePackageID(ownerText, section.ownerPackage);
  section.schemaVersion = 1u;
  section.state = CT::Persistence::NamespaceSectionState::Active;
  const std::string payload(textBytes, 'x');
  for (std::size_t index = 0; index < fieldCount; ++index)
  {
    std::string name = "f";
    name += static_cast<char>('a' + (index / 26u));
    name += static_cast<char>('a' + (index % 26u));
    section.fields.push_back(NamespaceField{std::move(name), payload});
  }
  return section;
}

bool MeasureRoster(const SaveDocument& base, const CT::Content::ResolvedContent& resolved,
                   const CT::Content::PackageCatalog& catalog)
{
  for (const std::size_t count : {16u, 512u, 2048u})
  {
    SaveDocument document = base;
    document.campaign.battle.roster.clear();
    for (std::size_t index = 0; index < count; ++index)
    {
      std::string local = "c";
      local += std::to_string(100000u + index);
      const std::string idText = "battle.ct:battle.character/" + local;
      document.campaign.battle.roster.push_back(
        CT::Battle::BattleCampaignState::RosterEntry{ParseOrDie(idText), static_cast<std::int64_t>(index), 1, {}});
    }
    std::vector<ContentReference> references;
    if (!Check(CT::Persistence::RecomputeRequiredReferences(document.campaign, {}, resolved, catalog, references),
               "recompute roster references"))
      return false;
    document.envelope.requiredReferences = std::move(references);
    std::string text;
    const auto serializeStart = Clock::now();
    if (!Check(CT::Persistence::SerializeSaveDocument(document, text), "serialize roster"))
      return false;
    const double serializeMs = ElapsedMs(serializeStart);
    SaveDocument parsed;
    const auto parseStart = Clock::now();
    if (!Check(CT::Persistence::ParseSaveDocument(text, parsed), "parse roster"))
      return false;
    const double parseMs = ElapsedMs(parseStart);
    std::println("roster count={} serialized_bytes={} required_refs={} serialize_ms={:.3f} parse_ms={:.3f}", count,
                 text.size(), document.envelope.requiredReferences.size(), serializeMs, parseMs);
  }
  return true;
}

bool MeasureWorld(const SaveDocument& base)
{
  if (!base.campaign.field.has_value() || !base.campaign.fieldWorld.has_value())
    return false;
  for (const std::size_t count : {16u, 256u, 1024u})
  {
    SaveDocument document = base;
    document.campaign.field->actors.clear();
    document.campaign.field->objects.clear();
    for (std::size_t index = 0; index < count; ++index)
    {
      std::string actorText = "a";
      actorText += std::to_string(100000u + index);
      CT::Field::FieldActorSnapshot actor;
      if (!Check(CT::Field::FieldActorID::Parse(actorText, actor.id), "actor id"))
        return false;
      actor.x = static_cast<std::int32_t>(index % 32u);
      actor.y = static_cast<std::int32_t>((index / 32u) % 32u);
      actor.steps = index;
      document.campaign.field->actors.push_back(std::move(actor));
      std::string objectText = "o";
      objectText += std::to_string(100000u + index);
      CT::Field::FieldObjectSnapshot object;
      if (!Check(CT::Field::FieldObjectID::Parse(objectText, object.id), "object id"))
        return false;
      object.x = static_cast<std::int32_t>(index % 16u);
      object.y = static_cast<std::int32_t>(index % 8u);
      document.campaign.field->objects.push_back(std::move(object));
    }
    std::string text;
    const auto serializeStart = Clock::now();
    if (!Check(CT::Persistence::SerializeSaveDocument(document, text), "serialize world"))
      return false;
    const double serializeMs = ElapsedMs(serializeStart);
    SaveDocument parsed;
    const auto parseStart = Clock::now();
    if (!Check(CT::Persistence::ParseSaveDocument(text, parsed), "parse world"))
      return false;
    const double parseMs = ElapsedMs(parseStart);
    std::println("world entities_each={} total_entities={} serialized_bytes={} serialize_ms={:.3f} parse_ms={:.3f}",
                 count, count * 2u, text.size(), serializeMs, parseMs);
  }
  return true;
}

bool MeasureSections(const SaveDocument& base)
{
  for (const std::size_t count : {1u, 8u, 32u, 64u})
  {
    SaveDocument document = base;
    document.sections.clear();
    for (std::size_t index = 0; index < count; ++index)
    {
      std::string ns = "perf.sec";
      ns += std::to_string(1000u + index);
      std::string owner = "perf_pkg";
      owner += std::to_string(1000u + index);
      document.sections.push_back(TextSection(ns, owner, 2u, 64u));
    }
    std::string text;
    const auto serializeStart = Clock::now();
    if (!Check(CT::Persistence::SerializeSaveDocument(document, text), "serialize sections"))
      return false;
    const double serializeMs = ElapsedMs(serializeStart);
    SaveDocument parsed;
    const auto parseStart = Clock::now();
    if (!Check(CT::Persistence::ParseSaveDocument(text, parsed), "parse sections"))
      return false;
    const double parseMs = ElapsedMs(parseStart);
    std::println("sections count={} serialized_bytes={} serialize_ms={:.3f} parse_ms={:.3f}", count, text.size(),
                 serializeMs, parseMs);
  }
  return true;
}

bool MeasurePayload(const SaveDocument& base)
{
  for (const std::size_t count : {1u, 4u, 16u, 64u})
  {
    SaveDocument document = base;
    document.sections.clear();
    for (std::size_t index = 0; index < count; ++index)
    {
      std::string ns = "perf.payload";
      ns += std::to_string(1000u + index);
      std::string owner = "perf_pkg";
      owner += std::to_string(1000u + index);
      document.sections.push_back(TextSection(ns, owner, 16u, 1024u));
    }
    std::string text;
    const auto serializeStart = Clock::now();
    if (!Check(CT::Persistence::SerializeSaveDocument(document, text), "serialize payload"))
      return false;
    const double serializeMs = ElapsedMs(serializeStart);
    SaveDocument parsed;
    const auto parseStart = Clock::now();
    if (!Check(CT::Persistence::ParseSaveDocument(text, parsed), "parse payload"))
      return false;
    const double parseMs = ElapsedMs(parseStart);
    std::println("payload sections={} bytes={} serialize_ms={:.3f} parse_ms={:.3f}", count, text.size(), serializeMs,
                 parseMs);
  }
  return true;
}

bool MeasureReferences(const SaveDocument& base)
{
  CT::Content::ContentFamily family;
  if (!Check(CT::Content::ParseContentFamily("perf.item", family), "reference family"))
    return false;
  for (const std::size_t count : {64u, 512u, 2048u})
  {
    SaveDocument document = base;
    document.envelope.requiredReferences.clear();
    for (std::size_t index = 0; index < count; ++index)
    {
      std::string targetText = "perf.ns:perf.item/r";
      targetText += std::to_string(100000u + index);
      document.envelope.requiredReferences.push_back(ContentReference{family, ParseOrDie(targetText)});
    }
    std::string text;
    const auto serializeStart = Clock::now();
    if (!Check(CT::Persistence::SerializeSaveDocument(document, text), "serialize references"))
      return false;
    const double serializeMs = ElapsedMs(serializeStart);
    SaveDocument parsed;
    const auto parseStart = Clock::now();
    if (!Check(CT::Persistence::ParseSaveDocument(text, parsed), "parse references"))
      return false;
    const double parseMs = ElapsedMs(parseStart);
    std::println("references count={} serialized_bytes={} serialize_ms={:.3f} parse_ms={:.3f}", count, text.size(),
                 serializeMs, parseMs);
  }
  return true;
}

std::string ChainPackageText(std::size_t versions)
{
  std::string text =
    "format ct-authored-content-v1\npackage chain_pkg\nversion 1.0.0\ncontributor chain_author\n"
    "namespace chain.slice\nnamespace chain.state\n\n"
    "definition chain.slice:campaign.definition/run\n  label \"Chain\"\n"
    "  profile \"chain_profile\"\n  root chain_pkg\n"
    "  bootstrap chain.slice:campaign.bootstrap/start\nend\n\n"
    "definition chain.slice:campaign.bootstrap/start\n  label \"Start\"\n"
    "  stage chain.slice:campaign.stage/start\nend\n\n"
    "definition chain.slice:campaign.stage/start\n  label \"Start\"\nend\n\n"
    "persistence_profile chain_profile 1\n\n";
  for (std::size_t version = 1; version <= versions; ++version)
    text += "persistence_schema chain.state " + std::to_string(version) + "\n  field integer value 0 100000\nend\n\n";
  for (std::size_t version = 1; version < versions; ++version)
  {
    text += "persistence_migration chain.state " + std::to_string(version) + " chain.state " +
            std::to_string(version + 1) + "\n  transform add value 1\nend\n\n";
  }
  return text;
}

bool MeasureMigrationChains(bool& rejectedOverBound)
{
  rejectedOverBound = false;
  for (const std::size_t versions : {2u, 8u, 16u, 17u, 18u})
  {
    TemporaryDirectory temp("ct_m9_budget", "migration");
    WriteText(temp.path / "chain_pkg.ctpkg", ChainPackageText(versions));
    CT::ContentIO::AuthoredContentSet set;
    std::shared_ptr<const CT::Content::ResolvedContent> resolved;
    if (!Check(LoadContent(temp.path, "chain.slice:campaign.definition/run", resolved, set), "chain content"))
      return false;
    std::unique_ptr<CT::Campaign::CampaignSession> session;
    CT::Campaign::CampaignOptions options;
    options.scriptSources = set.scriptSources;
    if (!Check(CT::Campaign::CampaignSession::Create(resolved, ParseOrDie("chain.slice:campaign.definition/run"), 3,
                                                     session, options),
               "chain campaign"))
      return false;
    SaveDocument source;
    if (!Check(CT::Persistence::CaptureCampaignSave(*session, resolved, set.catalog, {}, source), "chain capture"))
      return false;
    NamespaceSection section;
    if (!Check(CT::Content::ParseContentNamespace("chain.state", section.nameSpace), "chain namespace") ||
        !Check(CT::Content::ParsePackageID("chain_pkg", section.ownerPackage), "chain package"))
      return false;
    section.schemaVersion = 1u;
    section.fields.push_back(NamespaceField{"value", std::int64_t{0}});
    source.sections.push_back(std::move(section));
    if (!Check(CT::Persistence::ValidateSaveDocument(source), "chain source validate"))
      return false;
    SaveDocument candidate;
    CT::Persistence::CompatibilityReport report;
    const auto start = Clock::now();
    const Status status = CT::Persistence::PrepareSaveForLoad(source, *resolved, set.catalog, candidate, report);
    const double elapsed = ElapsedMs(start);
    const bool expectReject = versions > 17u;
    if (expectReject)
    {
      if (status.IsOk() || report.disposition != CT::Persistence::CompatibilityDisposition::MigrationResourceExhausted)
      {
        std::println(stderr, "m9-budget: migration chain {} was not rejected at configured bound", versions);
        return false;
      }
      rejectedOverBound = true;
      std::println("migration_chain versions={} edges={} rejected=1 disposition={} elapsed_ms={:.3f}", versions,
                   versions - 1u, CT::Persistence::ToString(report.disposition), elapsed);
      continue;
    }
    if (!Check(status, "migration chain") ||
        report.disposition != CT::Persistence::CompatibilityDisposition::CompatibleAfterMigration ||
        candidate.sections.empty() ||
        !std::holds_alternative<std::int64_t>(candidate.sections.front().fields.front().value) ||
        std::get<std::int64_t>(candidate.sections.front().fields.front().value) !=
          static_cast<std::int64_t>(versions - 1u))
    {
      std::println(stderr, "m9-budget: migration chain {} produced unexpected result", versions);
      return false;
    }
    std::println("migration_chain versions={} edges={} steps={} elapsed_ms={:.3f} rejected=0", versions, versions - 1u,
                 report.migrationSteps.size(), elapsed);
  }
  return true;
}

bool MakeCTSection(const CT::Content::ResolvedContent& resolved, const CT::Content::PackageCatalog& catalog,
                   NamespaceSection& out)
{
  std::vector<NamespaceField> fields;
  ContentID blade = ParseOrDie("battle.ct:battle.equipment/blade");
  fields.push_back(NamespaceField{"battles", std::int64_t{2}});
  fields.push_back(NamespaceField{"cleared", true});
  fields.push_back(NamespaceField{"last_location", std::string("outpost")});
  fields.push_back(NamespaceField{"trophy", blade});
  fields.push_back(NamespaceField{"wins", std::int64_t{1}});
  fields.push_back(NamespaceField{"streak", std::int64_t{0}});
  CT::Content::PackageID owner;
  ContentNamespace nameSpace;
  if (!Check(CT::Content::ParsePackageID("battle_ct_slice", owner), "section owner") ||
      !Check(CT::Content::ParseContentNamespace("battle.ct", nameSpace), "section namespace"))
    return false;
  return Check(CT::Persistence::CreateNamespaceSection(resolved, catalog, owner, nameSpace, std::move(fields), out),
               "create section");
}

bool MeasureRepeatedLoad(const SaveDocument& base, const std::shared_ptr<const CT::Content::ResolvedContent>& resolved,
                         const CT::Content::PackageCatalog& catalog)
{
  SaveDocument document = base;
  NamespaceSection section;
  if (!MakeCTSection(*resolved, catalog, section))
    return false;
  document.sections.push_back(std::move(section));
  std::vector<ContentReference> references;
  if (!Check(CT::Persistence::RecomputeRequiredReferences(document.campaign, document.sections, *resolved, catalog,
                                                          references),
             "repeat references"))
    return false;
  document.envelope.requiredReferences = std::move(references);
  CT::Campaign::CampaignOptions options;
  CT::ContentIO::AuthoredContentSet set;
  if (!Check(CT::ContentIO::IngestAuthoredContentDirectory(std::filesystem::path(CT_M9_BUDGET_CT_ROOT), set),
             "repeat ingest"))
    return false;
  options.scriptSources = set.scriptSources;
  CT::Persistence::CampaignLoadOptions loadOptions;
  loadOptions.campaignOptions = options;
  const auto start = Clock::now();
  std::uint64_t fingerprint = 0;
  std::size_t textBytes = 0;
  for (std::size_t iteration = 0; iteration < 50u; ++iteration)
  {
    std::string text;
    SaveDocument parsed;
    std::unique_ptr<CT::Campaign::CampaignSession> session;
    std::vector<NamespaceSection> sections;
    CT::Persistence::CompatibilityReport report;
    if (!Check(CT::Persistence::SerializeSaveDocument(document, text), "repeat serialize") ||
        !Check(CT::Persistence::ParseSaveDocument(text, parsed), "repeat parse") ||
        !Check(CT::Persistence::LoadCampaignSave(parsed, resolved, catalog, session, sections, report, loadOptions),
               "repeat load"))
      return false;
    fingerprint = session->SemanticFingerprint();
    textBytes = text.size();
  }
  const double elapsed = ElapsedMs(start);
  std::println(
    "repeated_save_load iterations=50 payload_bytes={} elapsed_ms={:.3f} per_iteration_ms={:.3f} "
    "fingerprint={:X}",
    textBytes, elapsed, elapsed / 50.0, fingerprint);
  return true;
}

bool MeasureRecovery(const SaveDocument& base, bool& rejectedOverBound)
{
  rejectedOverBound = false;
  for (const std::size_t count : {1u, 4u, 8u, 16u, 17u})
  {
    TemporaryDirectory temp("ct_m9_budget", "recovery");
    const std::filesystem::path root = temp.path / "saves";
    const CT::Persistence::PublicationResult saved =
      CT::Persistence::SaveToSlot(root, base.campaign.campaignID, "slot", base);
    if (!Check(saved.status, "recovery save") || !saved.boundaryCrossed)
      return false;
    std::filesystem::path directory;
    if (!Check(CT::Persistence::BuildSlotDirectory(root, base.campaign.campaignID, "slot", directory),
               "recovery directory"))
      return false;
    for (std::size_t index = 0; index < count; ++index)
    {
      std::string name = ".stage-1000-";
      name += std::to_string(index + 1u);
      name += ".tmp";
      WriteText(directory / name, "partial");
    }
    CT::Persistence::RecoveryReport report;
    const auto start = Clock::now();
    const Status status = CT::Persistence::RecoverSlot(root, base.campaign.campaignID, "slot", report);
    const double elapsed = ElapsedMs(start);
    const bool expectReject = count > 16u;
    if (expectReject)
    {
      if (status.IsOk() || report.diagnostics.empty() || report.diagnostics.front().code != "save.limit_exceeded")
      {
        std::println(stderr, "m9-budget: recovery artifact bound did not reject {} artifacts", count);
        return false;
      }
      rejectedOverBound = true;
      std::println("recovery artifacts={} rejected=1 elapsed_ms={:.3f}", count, elapsed);
      continue;
    }
    if (!Check(status, "recovery clean") || report.action != CT::Persistence::RecoveryReport::Action::CleanedStaging ||
        report.artifacts.size() != count)
    {
      std::println(stderr, "m9-budget: recovery cleaning failed for {} artifacts", count);
      return false;
    }
    CT::Persistence::RecoveryReport repeated;
    if (!Check(CT::Persistence::RecoverSlot(root, base.campaign.campaignID, "slot", repeated), "recovery repeat") ||
        repeated.action != CT::Persistence::RecoveryReport::Action::None || repeated.recovered)
    {
      std::println(stderr, "m9-budget: repeated recovery was not idempotent");
      return false;
    }
    std::println("recovery artifacts={} cleaned={} elapsed_ms={:.3f} rejected=0", count, report.artifacts.size(),
                 elapsed);
  }
  return true;
}

bool MeasureBounds(const SaveDocument& base)
{
  std::string text;
  if (!Check(CT::Persistence::SerializeSaveDocument(base, text), "bounds base serialize"))
    return false;
  std::size_t rejected = 0;
  {
    SaveLimits limits;
    limits.maxFileBytes = 32u;
    SaveDocument parsed;
    if (!CT::Persistence::ParseSaveDocument(text, parsed, limits))
      ++rejected;
  }
  {
    SaveLimits limits;
    limits.maxStringBytes = 3u;
    if (!CT::Persistence::ValidateSaveDocument(base, limits))
      ++rejected;
  }
  {
    SaveDocument document = base;
    document.sections.push_back(TextSection("perf.sec1", "perf_pkg1", 2u, 16u));
    document.sections.push_back(TextSection("perf.sec2", "perf_pkg2", 2u, 16u));
    SaveLimits limits;
    limits.maxSections = 1u;
    if (!CT::Persistence::ValidateSaveDocument(document, limits))
      ++rejected;
  }
  {
    SaveDocument document = base;
    CT::Content::ContentFamily family;
    (void)CT::Content::ParseContentFamily("perf.item", family);
    for (std::size_t index = 0; index < 4u; ++index)
    {
      std::string targetText = "perf.ns:perf.item/r";
      targetText += std::to_string(index);
      document.envelope.requiredReferences.push_back(ContentReference{family, ParseOrDie(targetText)});
    }
    SaveLimits limits;
    limits.maxReferences = 3u;
    if (!CT::Persistence::ValidateSaveDocument(document, limits))
      ++rejected;
  }
  {
    SaveLimits limits;
    limits.maxCollectionItems = 2u;
    SaveDocument document = base;
    if (document.campaign.field.has_value())
    {
      for (std::size_t index = 0; index < 3u; ++index)
      {
        CT::Field::FieldActorSnapshot actor;
        actor.id = CT::Field::FieldActorID{};
        document.campaign.field->actors.push_back(actor);
      }
      if (!CT::Persistence::ValidateSaveDocument(document, limits))
        ++rejected;
    }
  }
  std::println("bounds configured_rejections={} expected=5", rejected);
  return rejected == 5u;
}

} // namespace

int main()
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  if (!Check(LoadContent(std::filesystem::path(CT_M9_BUDGET_CT_ROOT), "battle.ct:campaign.definition/skirmish",
                         resolved, set),
             "load fixture"))
    return 1;
  CT::Campaign::CampaignOptions options;
  options.scriptSources = set.scriptSources;
  ContentID campaign = ParseOrDie("battle.ct:campaign.definition/skirmish");
  std::unique_ptr<CT::Campaign::CampaignSession> session;
  if (!Check(CT::Campaign::CampaignSession::Create(resolved, campaign, 42, session, options), "session"))
    return 1;
  SaveDocument base;
  if (!Check(CT::Persistence::CaptureCampaignSave(*session, resolved, set.catalog, {}, base), "capture base"))
    return 1;
  bool migrationRejected = false;
  bool recoveryRejected = false;
  if (!MeasureRoster(base, *resolved, set.catalog) || !MeasureWorld(base) || !MeasureSections(base) ||
      !MeasurePayload(base) || !MeasureReferences(base) || !MeasureMigrationChains(migrationRejected) ||
      !MeasureRepeatedLoad(base, resolved, set.catalog) || !MeasureRecovery(base, recoveryRejected) ||
      !MeasureBounds(base) || !migrationRejected || !recoveryRejected)
  {
    std::println(stderr, "m9-budget: measurement verification failed");
    return 1;
  }
#if defined(__APPLE__) || defined(__linux__)
  struct rusage usage{};
  if (::getrusage(RUSAGE_SELF, &usage) == 0)
    std::println("process max_rss_raw={}", usage.ru_maxrss);
#endif
  std::println("m9-budget: all measurements completed");
  return 0;
}
