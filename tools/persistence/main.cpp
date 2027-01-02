#include <ct/campaign/campaign_session.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/persistence_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/core/status.hpp>
#include <ct/core/text.hpp>
#include <ct/persistence/campaign_persistence.hpp>
#include <ct/persistence/compatibility.hpp>
#include <ct/persistence/save_document.hpp>
#include <ct/persistence/storage.hpp>
#include <ct/presentation/presentation.hpp>
#include <ct/sim/simulation.hpp>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace
{

using CT::Content::ContentID;
using CT::Core::Status;
using CT::Persistence::CampaignLoadOptions;
using CT::Persistence::CompatibilityReport;
using CT::Persistence::NamespaceField;
using CT::Persistence::NamespaceSection;
using CT::Persistence::PublicationResult;
using CT::Persistence::RecoveryReport;
using CT::Persistence::SaveDocument;
using CT::Persistence::SaveLimits;
using CT::Persistence::StorageOptions;

struct Options final
{
  std::string command{};
  std::string root{};
  std::string slot{};
  std::string campaignRoot{};
  std::string campaignID{};
  std::string savePath{};
  std::string outPath{};
  std::uint64_t seed{42};
  std::uint64_t advance{0};
  bool advanceGiven{false};
  std::vector<std::string> sectionSpecs{};
  std::vector<std::string> fieldOverrides{};
  std::vector<CT::Scripting::CapabilityGrant> grants{};
};

void PrintUsage(std::FILE* out)
{
  std::println(out,
               "Usage: gorgon-ritcher-persistence --command COMMAND [options]\n"
               "  create        --campaign-root DIR --campaign-id ID [--seed N] [--advance N]\n"
               "                [--section PACKAGE:NAMESPACE]... [--field NAMESPACE:NAME=VALUE]...\n"
               "                [--grant SCRIPT_ID=CAP,...]... [--out FILE] [--root DIR --slot NAME]\n"
               "  inspect       (--save FILE | --root DIR --campaign-id ID --slot NAME)\n"
               "  load          --campaign-root DIR --campaign-id ID --save FILE\n"
               "  continue      --campaign-root DIR --campaign-id ID --save FILE [--advance N]\n"
               "  compatibility --campaign-root DIR --campaign-id ID --save FILE\n"
               "  migrate       --campaign-root DIR --campaign-id ID --save FILE [--out FILE]\n"
               "  recover       --root DIR --campaign-id ID --slot NAME\n"
               "  diagnostics   --root DIR --campaign-id ID --slot NAME");
}

bool ParseU64(std::string_view text, std::uint64_t& out)
{
  if (text.empty())
    return false;
  std::uint64_t value = 0;
  const char* const begin = text.data();
  const char* const end = begin + text.size();
  const auto result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc{} || result.ptr != end)
    return false;
  out = value;
  return true;
}

bool ParseI64(std::string_view text, std::int64_t& out)
{
  if (text.empty())
    return false;
  std::int64_t value = 0;
  const char* const begin = text.data();
  const char* const end = begin + text.size();
  const auto result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc{} || result.ptr != end)
    return false;
  out = value;
  return true;
}

bool SplitGrant(std::string_view text, CT::Scripting::CapabilityGrant& out)
{
  const std::size_t equals = text.find('=');
  if (equals == std::string_view::npos || equals == 0)
    return false;
  if (!ContentID::Parse(text.substr(0, equals), out.script))
    return false;
  const std::string_view tokens = text.substr(equals + 1);
  if (tokens.empty())
    return true;
  std::size_t start = 0;
  while (start <= tokens.size())
  {
    const std::size_t comma = tokens.find(',', start);
    const std::size_t end = comma == std::string_view::npos ? tokens.size() : comma;
    if (end == start)
      return false;
    out.capabilities.emplace_back(tokens.substr(start, end - start));
    if (comma == std::string_view::npos)
      break;
    start = comma + 1;
  }
  return true;
}

bool ReportStatus(const Status& status, std::string_view context)
{
  if (status.IsOk())
    return true;
  const CT::Core::Diagnostic& diagnostic = status.Diagnostics().front();
  std::println(stderr, "gorgon-ritcher-persistence: {}: {}/{}: {}", context, CT::Core::ToString(diagnostic.category),
               diagnostic.code, diagnostic.message);
  return false;
}

void PrintDiagnostic(const CT::Core::Diagnostic& diagnostic)
{
  std::println("diagnostic category={} code={} message={}", CT::Core::ToString(diagnostic.category), diagnostic.code,
               diagnostic.message);
}

void PrintPublication(const PublicationResult& publication)
{
  std::println(
    "publication disposition={} boundary_crossed={} generation={} synchronization={} "
    "previous_recoverable={} recovery_recommended={} retry_new_generation={}",
    CT::Persistence::ToString(publication.disposition), publication.boundaryCrossed ? 1 : 0, publication.generation,
    CT::Persistence::ToString(publication.synchronization), publication.previousRecoverable ? 1 : 0,
    publication.recoveryRecommended ? 1 : 0, publication.retryMayPublishAnotherGeneration ? 1 : 0);
  if (!publication.status.IsOk())
    PrintDiagnostic(publication.status.Diagnostics().front());
}

int PublicationExitStatus(const PublicationResult& publication)
{
  if (publication.status.IsOk())
    return 0;
  return publication.boundaryCrossed ? 3 : 1;
}

bool ReadFileText(const std::filesystem::path& path, std::string& out)
{
  std::ifstream input(path, std::ios::binary);
  if (!input)
    return false;
  out.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
  return input.good() || input.eof();
}

bool WriteFileText(const std::filesystem::path& path, std::string_view text)
{
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output)
    return false;
  output.write(text.data(), static_cast<std::streamsize>(text.size()));
  return output.good();
}

bool LoadContent(const std::string& rootText, const std::string& campaignText,
                 std::shared_ptr<const CT::Content::ResolvedContent>& resolved, CT::ContentIO::AuthoredContentSet& set)
{
  if (!ReportStatus(CT::ContentIO::IngestAuthoredContentDirectory(std::filesystem::path(rootText), set), "content"))
    return false;
  ContentID campaign;
  if (!ReportStatus(ContentID::Parse(campaignText, campaign), "campaign identity"))
    return false;
  return ReportStatus(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaign, resolved), "resolve");
}

void FillProviderCapabilities(CT::Presentation::ProviderDeclaration& declaration)
{
  declaration.name = "headless_full";
  const auto add = [&declaration](std::string token, std::uint32_t version)
  { declaration.capabilities.push_back(CT::Presentation::ProviderCapability{std::move(token), version}); };
  add("core.color", 1);
  add("core.layers", 1);
  add("core.text", 1);
  add("core.ui", 1);
  add("core.audio_cue", 1);
  add("standard.true_color", 1);
  add("standard.utf8_text", 1);
  add("standard.proportional_text", 1);
  add("standard.clip_region", 1);
  add("standard.camera", 1);
  add("standard.transitions", 1);
  add("standard.sequence_audio", 1);
  add("modern.high_resolution", 2);
  add("modern.widescreen", 1);
  add("modern.additional_layers", 1);
  add("modern.parallax", 1);
  add("modern.palette_animation", 1);
  add("modern.particles", 1);
  add("modern.dynamic_lighting", 1);
  add("modern.programmable_effects", 1);
  add("modern.multi_locale", 1);
  add("modern.high_gain_mixing", 1);
  add("studio.parallax_boost", 1);
}

struct FieldOverride final
{
  std::string nameSpace{};
  std::string name{};
  std::string value{};
};

bool ParseOverride(std::string_view text, FieldOverride& out)
{
  const std::size_t equals = text.find('=');
  const std::size_t colon = text.find(':');
  if (equals == std::string_view::npos || colon == std::string_view::npos || colon > equals)
    return false;
  out.nameSpace = std::string(text.substr(0, colon));
  out.name = std::string(text.substr(colon + 1, equals - colon - 1));
  out.value = std::string(text.substr(equals + 1));
  return !out.nameSpace.empty() && !out.name.empty();
}

bool BuildSections(const Options& options, const CT::Content::ResolvedContent& resolved,
                   const CT::Content::PackageCatalog& catalog, std::vector<NamespaceSection>& out)
{
  std::vector<FieldOverride> overrides;
  for (const std::string& spec : options.fieldOverrides)
  {
    FieldOverride overrideValue;
    if (!ParseOverride(spec, overrideValue))
    {
      std::println(stderr, "gorgon-ritcher-persistence: invalid --field value: {}", spec);
      return false;
    }
    overrides.push_back(std::move(overrideValue));
  }
  std::vector<bool> used(overrides.size(), false);
  for (const std::string& spec : options.sectionSpecs)
  {
    const std::size_t colon = spec.find(':');
    if (colon == std::string::npos)
    {
      std::println(stderr, "gorgon-ritcher-persistence: invalid --section value: {}", spec);
      return false;
    }
    CT::Content::PackageID owner;
    CT::Content::ContentNamespace nameSpace;
    if (!ReportStatus(CT::Content::ParsePackageID(spec.substr(0, colon), owner), "section owner") ||
        !ReportStatus(CT::Content::ParseContentNamespace(spec.substr(colon + 1), nameSpace), "section namespace"))
      return false;
    const CT::Content::ContentPackage* package = catalog.Find(owner);
    if (package == nullptr)
    {
      std::println(stderr, "gorgon-ritcher-persistence: unknown section owner package: {}", owner.Value());
      return false;
    }
    const std::uint32_t version = CT::Persistence::LatestSchemaVersion(*package, nameSpace);
    const CT::Content::PersistenceSchemaDefinition* schema =
      version == 0u ? nullptr : CT::Persistence::FindSchema(*package, nameSpace, version);
    if (schema == nullptr)
    {
      std::println(stderr, "gorgon-ritcher-persistence: no schema for section namespace: {}", nameSpace.Value());
      return false;
    }
    std::vector<NamespaceField> fields;
    for (const CT::Content::PersistenceFieldDefinition& field : schema->fields)
    {
      std::string value;
      bool overridden = false;
      for (std::size_t index = 0; index < overrides.size(); ++index)
        if (!used[index] && overrides[index].nameSpace == nameSpace.Value() && overrides[index].name == field.name)
        {
          value = overrides[index].value;
          used[index] = true;
          overridden = true;
          break;
        }
      NamespaceField entry;
      entry.name = field.name;
      switch (field.type)
      {
        case CT::Content::PersistenceFieldType::Integer:
        {
          std::int64_t parsed = field.minimum;
          if (overridden)
          {
            if (!ParseI64(value, parsed))
            {
              std::println(stderr, "gorgon-ritcher-persistence: invalid integer field value: {}", value);
              return false;
            }
          }
          entry.value = parsed;
          break;
        }
        case CT::Content::PersistenceFieldType::Boolean:
        {
          bool parsed = false;
          if (overridden)
          {
            if (value == "true" || value == "1")
              parsed = true;
            else if (value == "false" || value == "0")
              parsed = false;
            else
            {
              std::println(stderr, "gorgon-ritcher-persistence: invalid boolean field value: {}", value);
              return false;
            }
          }
          entry.value = parsed;
          break;
        }
        case CT::Content::PersistenceFieldType::Text:
          entry.value = value;
          break;
        case CT::Content::PersistenceFieldType::Reference:
        {
          ContentID parsed;
          if (!overridden || !ContentID::Parse(value, parsed))
          {
            std::println(stderr, "gorgon-ritcher-persistence: reference field requires --field {}:{}=CONTENT_ID",
                         nameSpace.Value(), field.name);
            return false;
          }
          entry.value = parsed;
          break;
        }
      }
      fields.push_back(std::move(entry));
    }
    NamespaceSection section;
    if (!ReportStatus(
          CT::Persistence::CreateNamespaceSection(resolved, catalog, owner, nameSpace, std::move(fields), section),
          "section"))
      return false;
    out.push_back(std::move(section));
  }
  for (std::size_t index = 0; index < overrides.size(); ++index)
    if (!used[index])
    {
      std::println(stderr, "gorgon-ritcher-persistence: --field does not match a selected section field: {}:{}",
                   overrides[index].nameSpace, overrides[index].name);
      return false;
    }
  return true;
}

CampaignLoadOptions MakeLoadOptions(const Options& options, const CT::ContentIO::AuthoredContentSet& set,
                                    CT::Presentation::HeadlessRecordingProvider& provider)
{
  CampaignLoadOptions loadOptions;
  loadOptions.campaignOptions.scriptSources = set.scriptSources;
  loadOptions.campaignOptions.scriptGrants = options.grants;
  loadOptions.campaignOptions.presentationProvider = &provider;
  return loadOptions;
}

bool LoadDocumentSource(const Options& options, SaveDocument& out)
{
  if (!options.savePath.empty())
  {
    std::string text;
    if (!ReadFileText(options.savePath, text))
    {
      std::println(stderr, "gorgon-ritcher-persistence: cannot read save file");
      return false;
    }
    return ReportStatus(CT::Persistence::ParseSaveDocument(text, out), "parse save");
  }
  ContentID campaign;
  if (!ReportStatus(ContentID::Parse(options.campaignID, campaign), "campaign identity"))
    return false;
  return ReportStatus(CT::Persistence::LoadFromSlot(options.root, campaign, options.slot, out), "load slot");
}

void PrintSection(const NamespaceSection& section)
{
  std::println("section namespace={} owner={} owner_version={} schema={} state={} fields={}", section.nameSpace.Value(),
               section.ownerPackage.Value(),
               section.ownerPackageVersion.has_value() ? section.ownerPackageVersion->Canonical() : "unknown",
               section.schemaVersion, CT::Persistence::ToString(section.state), section.fields.size());
  for (const NamespaceField& field : section.fields)
    if (const auto* integerValue = std::get_if<std::int64_t>(&field.value))
      std::println("field namespace={} name={} type=integer value={}", section.nameSpace.Value(), field.name,
                   *integerValue);
    else if (const auto* booleanValue = std::get_if<bool>(&field.value))
      std::println("field namespace={} name={} type=boolean value={}", section.nameSpace.Value(), field.name,
                   *booleanValue ? 1 : 0);
    else if (const auto* textValue = std::get_if<std::string>(&field.value))
      std::println("field namespace={} name={} type=text value={}", section.nameSpace.Value(), field.name, *textValue);
    else if (const auto* referenceValue = std::get_if<ContentID>(&field.value))
      std::println("field namespace={} name={} type=reference value={}", section.nameSpace.Value(), field.name,
                   referenceValue->Canonical());
}

void PrintDocument(const SaveDocument& document, std::string_view prefix)
{
  const CT::Persistence::SaveEnvelope& envelope = document.envelope;
  std::println(
    "{} format={} save_schema={} campaign_state_schema={} engine_version={} campaign={} profile={} "
    "profile_version={} content_revision={} content_fingerprint={} generation={} packages={} sections={} "
    "required_refs={}",
    prefix, CT::Persistence::SaveFormatToken, envelope.saveSchemaVersion, envelope.campaignStateSchemaVersion,
    envelope.engineVersion, envelope.campaignID.Canonical(), envelope.profileName, envelope.profileVersion,
    envelope.contentRevision, CT::Core::HexU64(envelope.contentFingerprint), envelope.generation,
    envelope.packages.size(), document.sections.size(), envelope.requiredReferences.size());
  for (const auto& package : envelope.packages)
    std::println("{}_package id={} version={}", prefix, package.id.Value(), package.version.Canonical());
  for (const auto& reference : envelope.requiredReferences)
    std::println("{}_required_ref family={} target={}", prefix, reference.expectedFamily.Value(),
                 reference.target.Canonical());
  for (const NamespaceSection& section : document.sections)
    PrintSection(section);
}

void PrintReport(const CompatibilityReport& report)
{
  std::println("compatibility disposition={} loadable={} migrated={} inactive_retained={} steps={}",
               CT::Persistence::ToString(report.disposition), report.loadable ? 1 : 0, report.migrated ? 1 : 0,
               report.inactiveRetained ? 1 : 0, report.migrationSteps.size());
  for (const std::string& step : report.migrationSteps)
    std::println("migration_step {}", step);
  for (const CT::Core::Diagnostic& diagnostic : report.diagnostics)
    PrintDiagnostic(diagnostic);
}

int RunCreate(const Options& options)
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  if (!LoadContent(options.campaignRoot, options.campaignID, resolved, set))
    return 1;
  CT::Presentation::ProviderDeclaration declaration;
  FillProviderCapabilities(declaration);
  CT::Presentation::HeadlessRecordingProvider provider(std::move(declaration), 4096);
  CT::Campaign::CampaignOptions campaignOptions;
  campaignOptions.scriptSources = set.scriptSources;
  campaignOptions.scriptGrants = options.grants;
  campaignOptions.presentationProvider = &provider;
  ContentID campaign;
  if (!ReportStatus(ContentID::Parse(options.campaignID, campaign), "campaign identity"))
    return 1;
  std::unique_ptr<CT::Campaign::CampaignSession> session;
  if (!ReportStatus(CT::Campaign::CampaignSession::Create(resolved, campaign, options.seed, session, campaignOptions),
                    "campaign create"))
    return 1;
  for (std::uint64_t tick = 0; tick < options.advance; ++tick)
    if (!ReportStatus(session->Advance(), "campaign advance"))
      return 1;
  std::vector<NamespaceSection> sections;
  if (!BuildSections(options, *resolved, set.catalog, sections))
    return 1;
  SaveDocument document;
  if (!ReportStatus(CT::Persistence::CaptureCampaignSave(*session, resolved, set.catalog, sections, document),
                    "capture"))
    return 1;
  if (!options.root.empty() || !options.slot.empty())
  {
    if (options.root.empty() || options.slot.empty())
    {
      std::println(stderr, "gorgon-ritcher-persistence: publication requires both --root and --slot");
      return 1;
    }
    const PublicationResult publication = CT::Persistence::SaveToSlot(options.root, campaign, options.slot, document);
    PrintPublication(publication);
    if (const int exitStatus = PublicationExitStatus(publication); exitStatus != 0)
    {
      (void)ReportStatus(publication.status, "publish");
      return exitStatus;
    }
    SaveDocument published;
    if (!ReportStatus(CT::Persistence::LoadFromSlot(options.root, campaign, options.slot, published), "reload"))
      return 1;
    document = std::move(published);
  }
  if (!options.outPath.empty())
  {
    std::string text;
    if (!ReportStatus(CT::Persistence::SerializeSaveDocument(document, text), "serialize"))
      return 1;
    if (!WriteFileText(options.outPath, text))
    {
      std::println(stderr, "gorgon-ritcher-persistence: cannot write output save");
      return 1;
    }
  }
  PrintDocument(document, "create");
  std::println("create_boundary lifecycle={} ticks={} fingerprint={} rng_streams={}",
               CT::Campaign::ToString(session->Lifecycle()), session->Simulation().CurrentTick(),
               CT::Core::HexU64(session->SemanticFingerprint()), session->Simulation().RNG().StreamCount());
  return 0;
}

int RunInspect(const Options& options)
{
  SaveDocument document;
  if (!LoadDocumentSource(options, document))
    return 1;
  if (!ReportStatus(CT::Persistence::ValidateSaveDocument(document), "validate"))
    return 1;
  PrintDocument(document, "inspect");
  std::println("inspect_valid=1 lifecycle={} ticks={} rng_streams={} event_contexts={}",
               CT::Campaign::ToString(document.campaign.lifecycle), document.campaign.simulation.completedTicks,
               document.campaign.simulation.rngStreams.size(), document.campaign.eventRuntime.contexts.size());
  return 0;
}

int RunCompatibility(const Options& options, bool restore, bool continuation, bool migrate)
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  if (!LoadContent(options.campaignRoot, options.campaignID, resolved, set))
    return 1;
  SaveDocument source;
  if (!LoadDocumentSource(options, source))
    return 1;
  if (!restore && !continuation && !migrate)
  {
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status = CT::Persistence::PrepareSaveForLoad(source, *resolved, set.catalog, candidate, report);
    PrintReport(report);
    if (!status.IsOk())
    {
      if (!ReportStatus(status, "compatibility"))
        return 1;
    }
    return 0;
  }
  CT::Presentation::ProviderDeclaration declaration;
  FillProviderCapabilities(declaration);
  CT::Presentation::HeadlessRecordingProvider provider(std::move(declaration), 4096);
  CampaignLoadOptions loadOptions = MakeLoadOptions(options, set, provider);
  std::unique_ptr<CT::Campaign::CampaignSession> session;
  std::vector<NamespaceSection> sections;
  CompatibilityReport report;
  const Status status =
    CT::Persistence::LoadCampaignSave(source, resolved, set.catalog, session, sections, report, loadOptions);
  PrintReport(report);
  if (!status.IsOk())
  {
    if (!ReportStatus(status, "load"))
      return 1;
  }
  if (session == nullptr)
    return 1;
  std::println("loaded lifecycle={} ticks={} fingerprint={} sections={}", CT::Campaign::ToString(session->Lifecycle()),
               session->Simulation().CurrentTick(), CT::Core::HexU64(session->SemanticFingerprint()), sections.size());
  if (migrate)
  {
    SaveDocument migrated;
    if (!ReportStatus(CT::Persistence::CaptureCampaignSave(*session, resolved, set.catalog, sections, migrated),
                      "migrated capture"))
      return 1;
    PrintDocument(migrated, "migrated");
    if (!options.outPath.empty())
    {
      std::string text;
      if (!ReportStatus(CT::Persistence::SerializeSaveDocument(migrated, text), "serialize migrated"))
        return 1;
      if (!WriteFileText(options.outPath, text))
      {
        std::println(stderr, "gorgon-ritcher-persistence: cannot write migrated save");
        return 1;
      }
    }
  }
  if (continuation)
  {
    const std::uint64_t steps = options.advanceGiven ? options.advance : 3u;
    const std::uint64_t before = session->SemanticFingerprint();
    for (std::uint64_t step = 0; step < steps; ++step)
      if (!ReportStatus(session->Advance(), "continue"))
        return 1;
    for (const NamespaceSection& section : sections)
      PrintSection(section);
    std::println("continuation advances={} before_fingerprint={} after_fingerprint={} ticks={} rng_streams={}", steps,
                 CT::Core::HexU64(before), CT::Core::HexU64(session->SemanticFingerprint()),
                 session->Simulation().CurrentTick(), session->Simulation().RNG().StreamCount());
  }
  return 0;
}

int RunRecover(const Options& options)
{
  ContentID campaign;
  if (!ReportStatus(ContentID::Parse(options.campaignID, campaign), "campaign identity"))
    return 1;
  RecoveryReport report;
  const Status status = CT::Persistence::RecoverSlot(options.root, campaign, options.slot, report);
  std::println("recover action={} recovered={} generation={} cleanup_complete={} artifacts={}",
               static_cast<unsigned>(report.action), report.recovered ? 1 : 0, report.generation,
               report.cleanupComplete ? 1 : 0, report.artifacts.size());
  PrintPublication(report.publication);
  for (const std::string& artifact : report.artifacts)
    std::println("artifact name={}", artifact);
  for (const CT::Core::Diagnostic& diagnostic : report.diagnostics)
    PrintDiagnostic(diagnostic);
  if (!status.IsOk())
  {
    (void)ReportStatus(status, "recover");
    return report.publication.boundaryCrossed ? 3 : 1;
  }
  return 0;
}

int RunDiagnostics(const Options& options)
{
  ContentID campaign;
  if (!ReportStatus(ContentID::Parse(options.campaignID, campaign), "campaign identity"))
    return 1;
  CT::Persistence::SlotInspection inspection;
  if (!ReportStatus(CT::Persistence::InspectSlot(options.root, campaign, options.slot, inspection), "inspect slot"))
    return 1;
  std::println(
    "diagnostics has_current={} current_valid={} has_previous={} previous_valid={} generation={} "
    "campaign={} profile={} profile_version={} content_revision={} size_bytes={}",
    inspection.hasCurrent ? 1 : 0, inspection.currentValid ? 1 : 0, inspection.hasPrevious ? 1 : 0,
    inspection.previousValid ? 1 : 0, inspection.generation, inspection.campaignID.Canonical(), inspection.profileName,
    inspection.profileVersion, inspection.contentRevision, inspection.sizeBytes);
  for (const CT::Persistence::SlotArtifactInfo& artifact : inspection.artifacts)
    std::println("artifact name={} kind={} valid={} symlink={} generation={} code={}", artifact.name, artifact.kind,
                 artifact.valid ? 1 : 0, artifact.symlink ? 1 : 0, artifact.generation, artifact.code);
  for (const CT::Core::Diagnostic& diagnostic : inspection.diagnostics)
    PrintDiagnostic(diagnostic);
  return 0;
}

} // namespace

int main(int argc, char** argv)
{
  Options options;
  for (int index = 1; index < argc; ++index)
  {
    const std::string argument = argv[index];
    if (argument == "--help" || argument == "-h")
    {
      PrintUsage(stdout);
      return 0;
    }
    if (argument == "--command" || argument == "--root" || argument == "--slot" || argument == "--campaign-root" ||
        argument == "--campaign-id" || argument == "--save" || argument == "--out" || argument == "--seed" ||
        argument == "--advance" || argument == "--section" || argument == "--field" || argument == "--grant")
    {
      if (index + 1 >= argc)
      {
        std::println(stderr, "gorgon-ritcher-persistence: missing value for {}", argument);
        PrintUsage(stderr);
        return 2;
      }
      const std::string value = argv[++index];
      if (argument == "--command")
        options.command = value;
      else if (argument == "--root")
        options.root = value;
      else if (argument == "--slot")
        options.slot = value;
      else if (argument == "--campaign-root")
        options.campaignRoot = value;
      else if (argument == "--campaign-id")
        options.campaignID = value;
      else if (argument == "--save")
        options.savePath = value;
      else if (argument == "--out")
        options.outPath = value;
      else if (argument == "--seed")
      {
        if (!ParseU64(value, options.seed))
        {
          std::println(stderr, "gorgon-ritcher-persistence: invalid --seed value");
          return 2;
        }
      }
      else if (argument == "--advance")
      {
        if (!ParseU64(value, options.advance))
        {
          std::println(stderr, "gorgon-ritcher-persistence: invalid --advance value");
          return 2;
        }
        options.advanceGiven = true;
      }
      else if (argument == "--section")
        options.sectionSpecs.push_back(value);
      else if (argument == "--field")
        options.fieldOverrides.push_back(value);
      else if (argument == "--grant")
      {
        CT::Scripting::CapabilityGrant grant;
        if (!SplitGrant(value, grant))
        {
          std::println(stderr, "gorgon-ritcher-persistence: invalid --grant value");
          return 2;
        }
        options.grants.push_back(std::move(grant));
      }
      continue;
    }
    std::println(stderr, "gorgon-ritcher-persistence: unknown argument {}", argument);
    PrintUsage(stderr);
    return 2;
  }
  if (options.command == "create")
    return RunCreate(options);
  if (options.command == "inspect")
    return RunInspect(options);
  if (options.command == "compatibility")
    return RunCompatibility(options, false, false, false);
  if (options.command == "load")
    return RunCompatibility(options, true, false, false);
  if (options.command == "migrate")
    return RunCompatibility(options, true, false, true);
  if (options.command == "continue")
    return RunCompatibility(options, true, true, false);
  if (options.command == "recover")
    return RunRecover(options);
  if (options.command == "diagnostics")
    return RunDiagnostics(options);
  std::println(stderr, "gorgon-ritcher-persistence: unknown or missing --command");
  PrintUsage(stderr);
  return 2;
}
