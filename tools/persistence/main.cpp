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
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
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

void PrintUsage(std::ostream& out)
{
  out << "Usage: gorgon-ritcher-persistence --command COMMAND [options]\n"
      << "  create        --campaign-root DIR --campaign-id ID [--seed N] [--advance N]\n"
      << "                [--section PACKAGE:NAMESPACE]... [--field NAMESPACE:NAME=VALUE]...\n"
      << "                [--grant SCRIPT_ID=CAP,...]... [--out FILE] [--root DIR --slot NAME]\n"
      << "  inspect       (--save FILE | --root DIR --campaign-id ID --slot NAME)\n"
      << "  load          --campaign-root DIR --campaign-id ID --save FILE\n"
      << "  continue      --campaign-root DIR --campaign-id ID --save FILE [--advance N]\n"
      << "  compatibility --campaign-root DIR --campaign-id ID --save FILE\n"
      << "  migrate       --campaign-root DIR --campaign-id ID --save FILE [--out FILE]\n"
      << "  recover       --root DIR --campaign-id ID --slot NAME\n"
      << "  diagnostics   --root DIR --campaign-id ID --slot NAME\n";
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
  std::cerr << "gorgon-ritcher-persistence: " << context << ": " << CT::Core::ToString(diagnostic.category) << '/'
            << diagnostic.code << ": " << diagnostic.message << '\n';
  return false;
}

void PrintDiagnostic(const CT::Core::Diagnostic& diagnostic)
{
  std::cout << "diagnostic category=" << CT::Core::ToString(diagnostic.category) << " code=" << diagnostic.code
            << " message=" << diagnostic.message << '\n';
}

void PrintPublication(const PublicationResult& publication)
{
  std::cout << "publication disposition=" << CT::Persistence::ToString(publication.disposition)
            << " boundary_crossed=" << (publication.boundaryCrossed ? "1" : "0")
            << " generation=" << publication.generation
            << " synchronization=" << CT::Persistence::ToString(publication.synchronization)
            << " previous_recoverable=" << (publication.previousRecoverable ? "1" : "0")
            << " recovery_recommended=" << (publication.recoveryRecommended ? "1" : "0")
            << " retry_new_generation=" << (publication.retryMayPublishAnotherGeneration ? "1" : "0") << '\n';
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
      std::cerr << "gorgon-ritcher-persistence: invalid --field value: " << spec << '\n';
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
      std::cerr << "gorgon-ritcher-persistence: invalid --section value: " << spec << '\n';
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
      std::cerr << "gorgon-ritcher-persistence: unknown section owner package: " << owner.Value() << '\n';
      return false;
    }
    const std::uint32_t version = CT::Persistence::LatestSchemaVersion(*package, nameSpace);
    const CT::Content::PersistenceSchemaDefinition* schema =
      version == 0u ? nullptr : CT::Persistence::FindSchema(*package, nameSpace, version);
    if (schema == nullptr)
    {
      std::cerr << "gorgon-ritcher-persistence: no schema for section namespace: " << nameSpace.Value() << '\n';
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
              std::cerr << "gorgon-ritcher-persistence: invalid integer field value: " << value << '\n';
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
              std::cerr << "gorgon-ritcher-persistence: invalid boolean field value: " << value << '\n';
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
            std::cerr << "gorgon-ritcher-persistence: reference field requires --field " << nameSpace.Value() << ':'
                      << field.name << "=CONTENT_ID\n";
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
      std::cerr << "gorgon-ritcher-persistence: --field does not match a selected section field: "
                << overrides[index].nameSpace << ':' << overrides[index].name << '\n';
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
      std::cerr << "gorgon-ritcher-persistence: cannot read save file\n";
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
  std::cout << "section namespace=" << section.nameSpace.Value() << " owner=" << section.ownerPackage.Value()
            << " owner_version="
            << (section.ownerPackageVersion.has_value() ? section.ownerPackageVersion->Canonical() : "unknown")
            << " schema=" << section.schemaVersion << " state=" << CT::Persistence::ToString(section.state)
            << " fields=" << section.fields.size() << '\n';
  for (const NamespaceField& field : section.fields)
  {
    std::cout << "field namespace=" << section.nameSpace.Value() << " name=" << field.name << " type=";
    if (const auto* integerValue = std::get_if<std::int64_t>(&field.value))
      std::cout << "integer value=" << *integerValue << '\n';
    else if (const auto* booleanValue = std::get_if<bool>(&field.value))
      std::cout << "boolean value=" << (*booleanValue ? "1" : "0") << '\n';
    else if (const auto* textValue = std::get_if<std::string>(&field.value))
      std::cout << "text value=" << *textValue << '\n';
    else if (const auto* referenceValue = std::get_if<ContentID>(&field.value))
      std::cout << "reference value=" << referenceValue->Canonical() << '\n';
  }
}

void PrintDocument(const SaveDocument& document, std::string_view prefix)
{
  const CT::Persistence::SaveEnvelope& envelope = document.envelope;
  std::cout << prefix << " format=" << CT::Persistence::SaveFormatToken << " save_schema=" << envelope.saveSchemaVersion
            << " campaign_state_schema=" << envelope.campaignStateSchemaVersion
            << " engine_version=" << envelope.engineVersion << " campaign=" << envelope.campaignID.Canonical()
            << " profile=" << envelope.profileName << " profile_version=" << envelope.profileVersion
            << " content_revision=" << envelope.contentRevision
            << " content_fingerprint=" << CT::Core::HexU64(envelope.contentFingerprint)
            << " generation=" << envelope.generation << " packages=" << envelope.packages.size()
            << " sections=" << document.sections.size() << " required_refs=" << envelope.requiredReferences.size()
            << '\n';
  for (const auto& package : envelope.packages)
    std::cout << prefix << "_package id=" << package.id.Value() << " version=" << package.version.Canonical() << '\n';
  for (const auto& reference : envelope.requiredReferences)
    std::cout << prefix << "_required_ref family=" << reference.expectedFamily.Value()
              << " target=" << reference.target.Canonical() << '\n';
  for (const NamespaceSection& section : document.sections)
    PrintSection(section);
}

void PrintReport(const CompatibilityReport& report)
{
  std::cout << "compatibility disposition=" << CT::Persistence::ToString(report.disposition)
            << " loadable=" << (report.loadable ? "1" : "0") << " migrated=" << (report.migrated ? "1" : "0")
            << " inactive_retained=" << (report.inactiveRetained ? "1" : "0")
            << " steps=" << report.migrationSteps.size() << '\n';
  for (const std::string& step : report.migrationSteps)
    std::cout << "migration_step " << step << '\n';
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
      std::cerr << "gorgon-ritcher-persistence: publication requires both --root and --slot\n";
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
      std::cerr << "gorgon-ritcher-persistence: cannot write output save\n";
      return 1;
    }
  }
  PrintDocument(document, "create");
  std::cout << "create_boundary lifecycle=" << CT::Campaign::ToString(session->Lifecycle())
            << " ticks=" << session->Simulation().CurrentTick()
            << " fingerprint=" << CT::Core::HexU64(session->SemanticFingerprint())
            << " rng_streams=" << session->Simulation().RNG().StreamCount() << '\n';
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
  std::cout << "inspect_valid=1 lifecycle=" << CT::Campaign::ToString(document.campaign.lifecycle)
            << " ticks=" << document.campaign.simulation.completedTicks
            << " rng_streams=" << document.campaign.simulation.rngStreams.size()
            << " event_contexts=" << document.campaign.eventRuntime.contexts.size() << '\n';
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
  std::cout << "loaded lifecycle=" << CT::Campaign::ToString(session->Lifecycle())
            << " ticks=" << session->Simulation().CurrentTick()
            << " fingerprint=" << CT::Core::HexU64(session->SemanticFingerprint()) << " sections=" << sections.size()
            << '\n';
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
        std::cerr << "gorgon-ritcher-persistence: cannot write migrated save\n";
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
    std::cout << "continuation advances=" << steps << " before_fingerprint=" << CT::Core::HexU64(before)
              << " after_fingerprint=" << CT::Core::HexU64(session->SemanticFingerprint())
              << " ticks=" << session->Simulation().CurrentTick()
              << " rng_streams=" << session->Simulation().RNG().StreamCount() << '\n';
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
  std::cout << "recover action=" << static_cast<unsigned>(report.action)
            << " recovered=" << (report.recovered ? "1" : "0") << " generation=" << report.generation
            << " cleanup_complete=" << (report.cleanupComplete ? "1" : "0") << " artifacts=" << report.artifacts.size()
            << '\n';
  PrintPublication(report.publication);
  for (const std::string& artifact : report.artifacts)
    std::cout << "artifact name=" << artifact << '\n';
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
  std::cout << "diagnostics has_current=" << (inspection.hasCurrent ? "1" : "0")
            << " current_valid=" << (inspection.currentValid ? "1" : "0")
            << " has_previous=" << (inspection.hasPrevious ? "1" : "0")
            << " previous_valid=" << (inspection.previousValid ? "1" : "0") << " generation=" << inspection.generation
            << " campaign=" << inspection.campaignID.Canonical() << " profile=" << inspection.profileName
            << " profile_version=" << inspection.profileVersion << " content_revision=" << inspection.contentRevision
            << " size_bytes=" << inspection.sizeBytes << '\n';
  for (const CT::Persistence::SlotArtifactInfo& artifact : inspection.artifacts)
    std::cout << "artifact name=" << artifact.name << " kind=" << artifact.kind
              << " valid=" << (artifact.valid ? "1" : "0") << " symlink=" << (artifact.symlink ? "1" : "0")
              << " generation=" << artifact.generation << " code=" << artifact.code << '\n';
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
      PrintUsage(std::cout);
      return 0;
    }
    if (argument == "--command" || argument == "--root" || argument == "--slot" || argument == "--campaign-root" ||
        argument == "--campaign-id" || argument == "--save" || argument == "--out" || argument == "--seed" ||
        argument == "--advance" || argument == "--section" || argument == "--field" || argument == "--grant")
    {
      if (index + 1 >= argc)
      {
        std::cerr << "gorgon-ritcher-persistence: missing value for " << argument << '\n';
        PrintUsage(std::cerr);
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
          std::cerr << "gorgon-ritcher-persistence: invalid --seed value\n";
          return 2;
        }
      }
      else if (argument == "--advance")
      {
        if (!ParseU64(value, options.advance))
        {
          std::cerr << "gorgon-ritcher-persistence: invalid --advance value\n";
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
          std::cerr << "gorgon-ritcher-persistence: invalid --grant value\n";
          return 2;
        }
        options.grants.push_back(std::move(grant));
      }
      continue;
    }
    std::cerr << "gorgon-ritcher-persistence: unknown argument " << argument << '\n';
    PrintUsage(std::cerr);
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
  std::cerr << "gorgon-ritcher-persistence: unknown or missing --command\n";
  PrintUsage(std::cerr);
  return 2;
}
