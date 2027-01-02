#include "test_file_support.hpp"
#include "test_m3_common.hpp"

#include <ct/content/campaign_definition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/content_io/authored_content.hpp>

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

using CT::Content::CampaignDefinition;
using CT::Content::ContentID;
using CT::Content::ContentPackage;
using CT::Content::ContentReference;
using CT::Content::EventContextKind;
using CT::Content::EventDefinition;
using CT::Content::ResolvedContent;
using CT::Content::ScriptDefinition;
using CT::Core::ErrorCategory;
using CT::Core::Status;

constexpr std::string_view BasePackage = R"PKG(# M5 authored script and event package.
format ct-authored-content-v1
package base_pkg
version 1.0.0
contributor base_team
namespace test.base

definition test.base:campaign.definition/demo
  label "M5 base campaign"
  profile "m5_base"
  root base_pkg
  bootstrap test.base:campaign.bootstrap/start
end

definition test.base:campaign.bootstrap/start
  label "Start"
  stage test.base:campaign.stage/start
end

definition test.base:campaign.flag/ready
  label "Ready"
end

definition test.base:campaign.stage/start
  label "Start stage"
  transition ready
    condition flag_equals test.base:campaign.flag/ready 0
    effect flag_set test.base:campaign.flag/ready 1
    target test.base:campaign.stage/start
  end
end

definition test.base:script.definition/probe
  label "Probe"
  description "Original authored script."
  source "scripts/probe.luau"
  entry "probe"
  host_api 1
  capability state.read
end

definition test.base:event.definition/go
  label "Go"
  trigger go
  context campaign
  script test.base:script.definition/probe
end
)PKG";

constexpr std::string_view VariantPackage = R"PKG(format ct-authored-content-v1
package variant_pkg
version 1.0.0
contributor variant_team
namespace test.variant
dependency base_pkg =1.0.0

definition test.variant:campaign.definition/variant
  label "M5 variant campaign"
  profile "m5_variant"
  root base_pkg
  root variant_pkg
  bootstrap test.base:campaign.bootstrap/start
end

operation test.base:script.definition/probe replace
  label "Replaced probe"
  description "Replaced authored script."
  source "scripts/replaced.luau"
  entry "replaced"
  host_api 1
  capability state.write
  capability state.read
end

operation test.base:event.definition/go replace
  label "Replaced go"
  trigger go
  context actor
  script test.base:script.definition/probe
end
)PKG";

constexpr std::string_view DuplicatePackage = R"PKG(format ct-authored-content-v1
package extra_pkg
version 1.0.0
contributor extra_team
namespace test.extra
dependency base_pkg =1.0.0

definition test.extra:event.definition/other
  label "Other"
  trigger go
  context campaign
  script test.base:script.definition/probe
end
)PKG";

ContentID ScriptIDValue()
{
  ContentID id;
  const Status status = ContentID::Parse("test.base:script.definition/probe", id);
  (void)status;
  return id;
}

ContentID ResolvedIDValue()
{
  ContentID id;
  const Status status = ContentID::Parse("test.base:campaign.definition/demo", id);
  (void)status;
  return id;
}

Status ResolveCampaign(const CT::ContentIO::AuthoredContentSet& set, std::string_view idText,
                       std::shared_ptr<const ResolvedContent>& out)
{
  ContentID id;
  Status status = ContentID::Parse(idText, id);
  if (!status)
    return status;
  return CT::ContentIO::ResolveAuthoredCampaign(set.catalog, id, out);
}

bool TestTypedValidationAndParse()
{
  TEST_OK(CT::Content::ValidateScriptSourcePath("scripts/probe.luau"));
  TEST_OK(CT::Content::ValidateScriptSourcePath("nested/dir/probe_1.luau"));
  for (const std::string_view bad : {"", "scripts/probe.txt", "../probe.luau", "scripts//probe.luau", "/probe.luau",
                                     "scripts/./probe.luau", "scripts\\probe.luau", "scripts/../probe.luau"})
    TEST_ERROR(CT::Content::ValidateScriptSourcePath(bad), ErrorCategory::Validation, "content.invalid_script_source");

  TEST_OK(CT::Content::ValidateScriptEntry("probe"));
  TEST_OK(CT::Content::ValidateScriptEntry("module.probe_entry"));
  for (const std::string_view bad : {"", ".probe", "probe.", "probe..entry", "1probe", "probe-entry"})
    TEST_ERROR(CT::Content::ValidateScriptEntry(bad), ErrorCategory::Validation, "content.invalid_script_entry");

  TEST_OK(CT::Content::ValidateCapabilityToken("state.read"));
  TEST_OK(CT::Content::ValidateCapabilityToken("event.emit"));
  for (const std::string_view bad : {"", "State.Read", "state..read", "state.", ".state", "state-read"})
    TEST_ERROR(CT::Content::ValidateCapabilityToken(bad), ErrorCategory::Validation,
               "content.invalid_capability_token");

  TEST_OK(CT::Content::ValidateEventTrigger("go"));
  TEST_OK(CT::Content::ValidateEventTrigger("go_event_2"));
  for (const std::string_view bad : {"", "Go", "1go", "go-event", "go event"})
    TEST_ERROR(CT::Content::ValidateEventTrigger(bad), ErrorCategory::Validation, "content.invalid_event_trigger");

  ContentID scriptID;
  TEST_OK(ContentID::Parse("test.base:script.definition/probe", scriptID));
  ScriptDefinition script;
  script.id = scriptID;
  script.label = "Probe";
  script.source = "scripts/probe.luau";
  script.entry = "probe";
  script.hostAPIVersion = CT::Content::ScriptHostAPIVersion;
  script.requestedCapabilities = {"state.read"};
  TEST_OK(CT::Content::ValidateNewScriptDefinition(script));
  script.requestedCapabilities = {"state.read", "state.read"};
  TEST_ERROR(CT::Content::ValidateNewScriptDefinition(script), ErrorCategory::Validation,
             "content.duplicate_capability");
  script.requestedCapabilities = {"state.read"};
  script.hostAPIVersion = 5;
  TEST_ERROR(CT::Content::ValidateNewScriptDefinition(script), ErrorCategory::Validation,
             "content.unsupported_script_host_api");
  script.hostAPIVersion = 1;
  script.id = CT::Content::ContentID{};
  TEST_ERROR(CT::Content::ValidateNewScriptDefinition(script), ErrorCategory::Validation,
             "content.definition_family_mismatch");

  ContentID eventID;
  TEST_OK(ContentID::Parse("test.base:event.definition/go", eventID));
  EventDefinition event;
  event.id = eventID;
  event.label = "Go";
  event.trigger = "go";
  event.context = EventContextKind::Campaign;
  CT::Content::ContentFamily scriptFamily;
  TEST_OK(CT::Content::ParseContentFamily("script.definition", scriptFamily));
  CT::Content::ContentFamily stageFamily;
  TEST_OK(CT::Content::ParseContentFamily("campaign.stage", stageFamily));
  event.script = ContentReference{scriptFamily, scriptID};
  TEST_OK(CT::Content::ValidateNewEventDefinition(event));
  event.script.expectedFamily = stageFamily;
  TEST_ERROR(CT::Content::ValidateNewEventDefinition(event), ErrorCategory::Validation, "content.invalid_reference");
  event.script = ContentReference{scriptFamily, scriptID};
  event.trigger = "Bad-Trigger";
  TEST_ERROR(CT::Content::ValidateNewEventDefinition(event), ErrorCategory::Validation,
             "content.invalid_event_trigger");

  ContentPackage package;
  std::string packageText(BasePackage);
  const std::string marker = "  capability state.read\n";
  const std::size_t position = packageText.find(marker);
  TEST_CHECK(position != std::string::npos);
  packageText.insert(position + marker.size(), "  capability state.read\n");
  TEST_ERROR(CT::ContentIO::ParsePackageText(packageText, "base.ctpkg", package), ErrorCategory::Validation,
             "content.duplicate_capability");
  packageText = BasePackage;
  const std::string sourceMarker = "  source \"scripts/probe.luau\"\n";
  const std::size_t sourcePosition = packageText.find(sourceMarker);
  TEST_CHECK(sourcePosition != std::string::npos);
  packageText.replace(sourcePosition, sourceMarker.size(), "  source \"../probe.luau\"\n");
  TEST_ERROR(CT::ContentIO::ParsePackageText(packageText, "base.ctpkg", package), ErrorCategory::Validation,
             "content.invalid_script_source");
  packageText = BasePackage;
  packageText.replace(sourcePosition, sourceMarker.size(), "  source \"scripts/probe.luau\"\n  mystery 1\n");
  TEST_ERROR(CT::ContentIO::ParsePackageText(packageText, "base.ctpkg", package), ErrorCategory::MalformedInput,
             "content_io.unknown_construct");
  return true;
}

bool TestIngestionAndCanonicalRoundtrip()
{
  TemporaryDirectory directory("ct_m5_content", "roundtrip");
  WriteText(directory.path / "base.ctpkg", BasePackage);
  WriteText(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\nend\n");
  WriteText(directory.path / "unreferenced.luau", "\xFF\xFE invalid source must never be loaded");

  CT::ContentIO::AuthoredContentSet set;
  TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set));
  TEST_CHECK(set.files.size() == 1u);
  TEST_CHECK(set.scriptSources.size() == 1u);
  TEST_CHECK(set.scriptSources[0].path == "scripts/probe.luau");
  TEST_CHECK(set.scriptSources[0].text.find("function probe") != std::string::npos);

  std::string canonical;
  TEST_OK(CT::ContentIO::SerializePackageCanonical(set.files[0].package, canonical));
  TEST_CHECK(canonical.find("script.definition/probe") != std::string::npos);
  TEST_CHECK(canonical.find("event.definition/go") != std::string::npos);
  TEST_CHECK(canonical.find("  capability state.read\n") != std::string::npos);
  ContentPackage reparsed;
  TEST_OK(CT::ContentIO::ParsePackageText(canonical, "canonical.ctpkg", reparsed));
  TEST_CHECK(reparsed == set.files[0].package);
  std::string canonicalAgain;
  TEST_OK(CT::ContentIO::SerializePackageCanonical(reparsed, canonicalAgain));
  TEST_CHECK(canonicalAgain == canonical);

  std::shared_ptr<const ResolvedContent> base;
  TEST_OK(ResolveCampaign(set, "test.base:campaign.definition/demo", base));
  const auto* script = base->Find(ScriptIDValue());
  TEST_CHECK(script != nullptr);
  const auto* definition = std::get_if<ScriptDefinition>(script);
  TEST_CHECK(definition != nullptr);
  TEST_CHECK(definition->source == "scripts/probe.luau");
  TEST_CHECK(definition->requestedCapabilities.size() == 1u);
  TEST_CHECK(base->Revision().starts_with("ct-content-v1-"));
  return true;
}

bool TestIngestionRejections()
{
  {
    TemporaryDirectory directory("ct_m5_content", "missing");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    CT::ContentIO::AuthoredContentSet set;
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set), ErrorCategory::Validation,
               "content_io.missing_source");
  }
  {
    TemporaryDirectory directory("ct_m5_content", "symlink");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    WriteText(directory.path / "real.luau", "function probe()\nend\n");
    std::error_code ec;
    std::filesystem::create_symlink(directory.path / "real.luau", directory.path / "scripts", ec);
    TEST_CHECK(!ec);
    CT::ContentIO::AuthoredContentSet set;
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set), ErrorCategory::Validation,
               "content_io.symlink_rejected");
  }
  {
    TemporaryDirectory directory("ct_m5_content", "badutf8");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    WriteText(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\nend\n\xFF");
    CT::ContentIO::AuthoredContentSet set;
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set), ErrorCategory::MalformedInput,
               "content_io.invalid_source");
  }
  {
    TemporaryDirectory directory("ct_m5_content", "control");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    WriteText(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\010\nend\n");
    CT::ContentIO::AuthoredContentSet set;
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set), ErrorCategory::MalformedInput,
               "content_io.invalid_source");
  }
  {
    TemporaryDirectory directory("ct_m5_content", "size");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    WriteText(directory.path / "scripts" / "probe.luau", "function probe()\n  return 123456789\nend\n");
    CT::ContentIO::AuthoredContentLimits limits;
    limits.maxSourceBytes = 8;
    CT::ContentIO::AuthoredContentSet set;
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set, limits),
               ErrorCategory::ResourceExhausted, "content_io.limit_exceeded");
  }
  {
    TemporaryDirectory directory("ct_m5_content", "count");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    WriteText(directory.path / "scripts" / "probe.luau", "function probe()\nend\n");
    CT::ContentIO::AuthoredContentLimits limits;
    limits.maxSourceFiles = 0;
    CT::ContentIO::AuthoredContentSet set;
    TEST_ERROR(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set, limits),
               ErrorCategory::ResourceExhausted, "content_io.limit_exceeded");
  }
  {
    TemporaryDirectory directory("ct_m5_content", "duplicate");
    WriteText(directory.path / "base.ctpkg", BasePackage);
    WriteText(directory.path / "extra.ctpkg", DuplicatePackage);
    WriteText(directory.path / "scripts" / "probe.luau", "function probe()\nend\n");
    CT::ContentIO::AuthoredContentSet set;
    TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set));
    ContentPackage package;
    std::string duplicateText(BasePackage);
    const std::string rootMarker = "  root base_pkg\n";
    const std::size_t rootPosition = duplicateText.find(rootMarker);
    TEST_CHECK(rootPosition != std::string::npos);
    duplicateText.insert(rootPosition + rootMarker.size(), "  root extra_pkg\n");
    TEST_OK(CT::ContentIO::ParsePackageText(duplicateText, "base2.ctpkg", package));
    CT::Content::PackageCatalog catalog;
    TEST_OK(catalog.Add(package));
    TEST_OK(catalog.Add(set.files[1].package));
    std::shared_ptr<const ResolvedContent> resolved;
    TEST_ERROR(CT::ContentIO::ResolveAuthoredCampaign(catalog, ResolvedIDValue(), resolved), ErrorCategory::Validation,
               "content.duplicate_event_trigger");
  }
  return true;
}

bool TestCompositionReplacement()
{
  TemporaryDirectory directory("ct_m5_content", "variant");
  WriteText(directory.path / "base.ctpkg", BasePackage);
  WriteText(directory.path / "variant.ctpkg", VariantPackage);
  WriteText(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\nend\n");
  WriteText(directory.path / "scripts" / "replaced.luau", "function replaced()\n  return 2\nend\n");
  CT::ContentIO::AuthoredContentSet set;
  TEST_OK(CT::ContentIO::IngestAuthoredContentDirectory(directory.path, set));
  TEST_CHECK(set.scriptSources.size() == 2u);

  std::shared_ptr<const ResolvedContent> base;
  std::shared_ptr<const ResolvedContent> variant;
  TEST_OK(ResolveCampaign(set, "test.base:campaign.definition/demo", base));
  TEST_OK(ResolveCampaign(set, "test.variant:campaign.definition/variant", variant));
  TEST_CHECK(base->Revision() != variant->Revision());

  const auto* baseScriptDefinition = base->Find(ScriptIDValue());
  const auto* variantScriptDefinition = variant->Find(ScriptIDValue());
  TEST_CHECK(baseScriptDefinition != nullptr);
  TEST_CHECK(variantScriptDefinition != nullptr);
  const auto* baseScript = std::get_if<ScriptDefinition>(baseScriptDefinition);
  const auto* variantScript = std::get_if<ScriptDefinition>(variantScriptDefinition);
  TEST_CHECK(baseScript != nullptr);
  TEST_CHECK(variantScript != nullptr);
  TEST_CHECK(baseScript->source == "scripts/probe.luau");
  TEST_CHECK(variantScript->label == "Replaced probe");
  TEST_CHECK(variantScript->source == "scripts/replaced.luau");
  TEST_CHECK(variantScript->entry == "replaced");
  TEST_CHECK((variantScript->requestedCapabilities == std::vector<std::string>{"state.read", "state.write"}));

  ContentID eventID;
  TEST_OK(ContentID::Parse("test.base:event.definition/go", eventID));
  const auto* baseEventDefinition = base->Find(eventID);
  const auto* variantEventDefinition = variant->Find(eventID);
  TEST_CHECK(baseEventDefinition != nullptr);
  TEST_CHECK(variantEventDefinition != nullptr);
  const auto* baseEvent = std::get_if<EventDefinition>(baseEventDefinition);
  const auto* variantEvent = std::get_if<EventDefinition>(variantEventDefinition);
  TEST_CHECK(baseEvent != nullptr);
  TEST_CHECK(variantEvent != nullptr);
  TEST_CHECK(baseEvent->context == EventContextKind::Campaign);
  TEST_CHECK(variantEvent->label == "Replaced go");
  TEST_CHECK(variantEvent->context == EventContextKind::Actor);
  return true;
}

} // namespace

int main()
{
  if (!TestTypedValidationAndParse())
    return 1;
  if (!TestIngestionAndCanonicalRoundtrip())
    return 1;
  if (!TestIngestionRejections())
    return 1;
  if (!TestCompositionReplacement())
    return 1;
  std::println("m5-content: all checks passed");
  return 0;
}
