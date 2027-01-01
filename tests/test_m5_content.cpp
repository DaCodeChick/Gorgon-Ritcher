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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::content::CampaignDefinition;
using ct::content::ContentId;
using ct::content::ContentPackage;
using ct::content::ContentReference;
using ct::content::EventContextKind;
using ct::content::EventDefinition;
using ct::content::ResolvedContent;
using ct::content::ScriptDefinition;
using ct::core::ErrorCategory;
using ct::core::Status;

struct TemporaryDirectory final
{
  std::filesystem::path path{};

  explicit TemporaryDirectory(std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / ("ct_m5_content_" + std::string(name));
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
    std::filesystem::create_directories(path, ec);
  }

  ~TemporaryDirectory()
  {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
};

void write_text(const std::filesystem::path& path, std::string_view text)
{
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

constexpr std::string_view kBasePackage = R"PKG(# M5 authored script and event package.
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

constexpr std::string_view kVariantPackage = R"PKG(format ct-authored-content-v1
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

constexpr std::string_view kDuplicatePackage = R"PKG(format ct-authored-content-v1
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

ContentId script_id_value()
{
  ContentId id;
  const Status status = ContentId::parse("test.base:script.definition/probe", id);
  (void)status;
  return id;
}

ContentId resolved_id_value()
{
  ContentId id;
  const Status status = ContentId::parse("test.base:campaign.definition/demo", id);
  (void)status;
  return id;
}

Status resolve_campaign(const ct::content_io::AuthoredContentSet& set, std::string_view id_text,
                        std::shared_ptr<const ResolvedContent>& out)
{
  ContentId id;
  Status status = ContentId::parse(id_text, id);
  if (!status)
    return status;
  return ct::content_io::resolve_authored_campaign(set.catalog, id, out);
}

bool test_typed_validation_and_parse()
{
  TEST_OK(ct::content::validate_script_source_path("scripts/probe.luau"));
  TEST_OK(ct::content::validate_script_source_path("nested/dir/probe_1.luau"));
  for (const std::string_view bad : {"", "scripts/probe.txt", "../probe.luau", "scripts//probe.luau", "/probe.luau",
                                     "scripts/./probe.luau", "scripts\\probe.luau", "scripts/../probe.luau"})
    TEST_ERROR(ct::content::validate_script_source_path(bad), ErrorCategory::validation,
               "content.invalid_script_source");

  TEST_OK(ct::content::validate_script_entry("probe"));
  TEST_OK(ct::content::validate_script_entry("module.probe_entry"));
  for (const std::string_view bad : {"", ".probe", "probe.", "probe..entry", "1probe", "probe-entry"})
    TEST_ERROR(ct::content::validate_script_entry(bad), ErrorCategory::validation, "content.invalid_script_entry");

  TEST_OK(ct::content::validate_capability_token("state.read"));
  TEST_OK(ct::content::validate_capability_token("event.emit"));
  for (const std::string_view bad : {"", "State.Read", "state..read", "state.", ".state", "state-read"})
    TEST_ERROR(ct::content::validate_capability_token(bad), ErrorCategory::validation,
               "content.invalid_capability_token");

  TEST_OK(ct::content::validate_event_trigger("go"));
  TEST_OK(ct::content::validate_event_trigger("go_event_2"));
  for (const std::string_view bad : {"", "Go", "1go", "go-event", "go event"})
    TEST_ERROR(ct::content::validate_event_trigger(bad), ErrorCategory::validation, "content.invalid_event_trigger");

  ContentId script_id;
  TEST_OK(ContentId::parse("test.base:script.definition/probe", script_id));
  ScriptDefinition script;
  script.id = script_id;
  script.label = "Probe";
  script.source = "scripts/probe.luau";
  script.entry = "probe";
  script.host_api_version = ct::content::kScriptHostApiVersion;
  script.requested_capabilities = {"state.read"};
  TEST_OK(ct::content::validate_new_script_definition(script));
  script.requested_capabilities = {"state.read", "state.read"};
  TEST_ERROR(ct::content::validate_new_script_definition(script), ErrorCategory::validation,
             "content.duplicate_capability");
  script.requested_capabilities = {"state.read"};
  script.host_api_version = 2;
  TEST_ERROR(ct::content::validate_new_script_definition(script), ErrorCategory::validation,
             "content.unsupported_script_host_api");
  script.host_api_version = 1;
  script.id = ct::content::ContentId{};
  TEST_ERROR(ct::content::validate_new_script_definition(script), ErrorCategory::validation,
             "content.definition_family_mismatch");

  ContentId event_id;
  TEST_OK(ContentId::parse("test.base:event.definition/go", event_id));
  EventDefinition event;
  event.id = event_id;
  event.label = "Go";
  event.trigger = "go";
  event.context = EventContextKind::campaign;
  ct::content::ContentFamily script_family;
  TEST_OK(ct::content::parse_content_family("script.definition", script_family));
  ct::content::ContentFamily stage_family;
  TEST_OK(ct::content::parse_content_family("campaign.stage", stage_family));
  event.script = ContentReference{script_family, script_id};
  TEST_OK(ct::content::validate_new_event_definition(event));
  event.script.expected_family = stage_family;
  TEST_ERROR(ct::content::validate_new_event_definition(event), ErrorCategory::validation, "content.invalid_reference");
  event.script = ContentReference{script_family, script_id};
  event.trigger = "Bad-Trigger";
  TEST_ERROR(ct::content::validate_new_event_definition(event), ErrorCategory::validation,
             "content.invalid_event_trigger");

  ContentPackage package;
  std::string package_text(kBasePackage);
  const std::string marker = "  capability state.read\n";
  const std::size_t position = package_text.find(marker);
  TEST_CHECK(position != std::string::npos);
  package_text.insert(position + marker.size(), "  capability state.read\n");
  TEST_ERROR(ct::content_io::parse_package_text(package_text, "base.ctpkg", package), ErrorCategory::validation,
             "content.duplicate_capability");
  package_text = kBasePackage;
  const std::string source_marker = "  source \"scripts/probe.luau\"\n";
  const std::size_t source_position = package_text.find(source_marker);
  TEST_CHECK(source_position != std::string::npos);
  package_text.replace(source_position, source_marker.size(), "  source \"../probe.luau\"\n");
  TEST_ERROR(ct::content_io::parse_package_text(package_text, "base.ctpkg", package), ErrorCategory::validation,
             "content.invalid_script_source");
  package_text = kBasePackage;
  package_text.replace(source_position, source_marker.size(), "  source \"scripts/probe.luau\"\n  mystery 1\n");
  TEST_ERROR(ct::content_io::parse_package_text(package_text, "base.ctpkg", package), ErrorCategory::malformed_input,
             "content_io.unknown_construct");
  return true;
}

bool test_ingestion_and_canonical_roundtrip()
{
  TemporaryDirectory directory("roundtrip");
  write_text(directory.path / "base.ctpkg", kBasePackage);
  write_text(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\nend\n");
  write_text(directory.path / "unreferenced.luau", "\xFF\xFE invalid source must never be loaded");

  ct::content_io::AuthoredContentSet set;
  TEST_OK(ct::content_io::ingest_authored_content_directory(directory.path, set));
  TEST_CHECK(set.files.size() == 1u);
  TEST_CHECK(set.script_sources.size() == 1u);
  TEST_CHECK(set.script_sources[0].path == "scripts/probe.luau");
  TEST_CHECK(set.script_sources[0].text.find("function probe") != std::string::npos);

  std::string canonical;
  TEST_OK(ct::content_io::serialize_package_canonical(set.files[0].package, canonical));
  TEST_CHECK(canonical.find("script.definition/probe") != std::string::npos);
  TEST_CHECK(canonical.find("event.definition/go") != std::string::npos);
  TEST_CHECK(canonical.find("  capability state.read\n") != std::string::npos);
  ContentPackage reparsed;
  TEST_OK(ct::content_io::parse_package_text(canonical, "canonical.ctpkg", reparsed));
  TEST_CHECK(reparsed == set.files[0].package);
  std::string canonical_again;
  TEST_OK(ct::content_io::serialize_package_canonical(reparsed, canonical_again));
  TEST_CHECK(canonical_again == canonical);

  std::shared_ptr<const ResolvedContent> base;
  TEST_OK(resolve_campaign(set, "test.base:campaign.definition/demo", base));
  const auto* script = base->find(script_id_value());
  TEST_CHECK(script != nullptr);
  const auto* definition = std::get_if<ScriptDefinition>(script);
  TEST_CHECK(definition != nullptr);
  TEST_CHECK(definition->source == "scripts/probe.luau");
  TEST_CHECK(definition->requested_capabilities.size() == 1u);
  TEST_CHECK(base->revision().starts_with("ct-content-v1-"));
  return true;
}

bool test_ingestion_rejections()
{
  {
    TemporaryDirectory directory("missing");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    ct::content_io::AuthoredContentSet set;
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(directory.path, set), ErrorCategory::validation,
               "content_io.missing_source");
  }
  {
    TemporaryDirectory directory("symlink");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    write_text(directory.path / "real.luau", "function probe()\nend\n");
    std::error_code ec;
    std::filesystem::create_symlink(directory.path / "real.luau", directory.path / "scripts", ec);
    TEST_CHECK(!ec);
    ct::content_io::AuthoredContentSet set;
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(directory.path, set), ErrorCategory::validation,
               "content_io.symlink_rejected");
  }
  {
    TemporaryDirectory directory("badutf8");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    write_text(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\nend\n\xFF");
    ct::content_io::AuthoredContentSet set;
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(directory.path, set), ErrorCategory::malformed_input,
               "content_io.invalid_source");
  }
  {
    TemporaryDirectory directory("control");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    write_text(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\010\nend\n");
    ct::content_io::AuthoredContentSet set;
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(directory.path, set), ErrorCategory::malformed_input,
               "content_io.invalid_source");
  }
  {
    TemporaryDirectory directory("size");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    write_text(directory.path / "scripts" / "probe.luau", "function probe()\n  return 123456789\nend\n");
    ct::content_io::AuthoredContentLimits limits;
    limits.max_source_bytes = 8;
    ct::content_io::AuthoredContentSet set;
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(directory.path, set, limits),
               ErrorCategory::resource_exhausted, "content_io.limit_exceeded");
  }
  {
    TemporaryDirectory directory("count");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    write_text(directory.path / "scripts" / "probe.luau", "function probe()\nend\n");
    ct::content_io::AuthoredContentLimits limits;
    limits.max_source_files = 0;
    ct::content_io::AuthoredContentSet set;
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(directory.path, set, limits),
               ErrorCategory::resource_exhausted, "content_io.limit_exceeded");
  }
  {
    TemporaryDirectory directory("duplicate");
    write_text(directory.path / "base.ctpkg", kBasePackage);
    write_text(directory.path / "extra.ctpkg", kDuplicatePackage);
    write_text(directory.path / "scripts" / "probe.luau", "function probe()\nend\n");
    ct::content_io::AuthoredContentSet set;
    TEST_OK(ct::content_io::ingest_authored_content_directory(directory.path, set));
    ContentPackage package;
    std::string duplicate_text(kBasePackage);
    const std::string root_marker = "  root base_pkg\n";
    const std::size_t root_position = duplicate_text.find(root_marker);
    TEST_CHECK(root_position != std::string::npos);
    duplicate_text.insert(root_position + root_marker.size(), "  root extra_pkg\n");
    TEST_OK(ct::content_io::parse_package_text(duplicate_text, "base2.ctpkg", package));
    ct::content::PackageCatalog catalog;
    TEST_OK(catalog.add(package));
    TEST_OK(catalog.add(set.files[1].package));
    std::shared_ptr<const ResolvedContent> resolved;
    TEST_ERROR(ct::content_io::resolve_authored_campaign(catalog, resolved_id_value(), resolved),
               ErrorCategory::validation, "content.duplicate_event_trigger");
  }
  return true;
}

bool test_composition_replacement()
{
  TemporaryDirectory directory("variant");
  write_text(directory.path / "base.ctpkg", kBasePackage);
  write_text(directory.path / "variant.ctpkg", kVariantPackage);
  write_text(directory.path / "scripts" / "probe.luau", "function probe()\n  return 1\nend\n");
  write_text(directory.path / "scripts" / "replaced.luau", "function replaced()\n  return 2\nend\n");
  ct::content_io::AuthoredContentSet set;
  TEST_OK(ct::content_io::ingest_authored_content_directory(directory.path, set));
  TEST_CHECK(set.script_sources.size() == 2u);

  std::shared_ptr<const ResolvedContent> base;
  std::shared_ptr<const ResolvedContent> variant;
  TEST_OK(resolve_campaign(set, "test.base:campaign.definition/demo", base));
  TEST_OK(resolve_campaign(set, "test.variant:campaign.definition/variant", variant));
  TEST_CHECK(base->revision() != variant->revision());

  const auto* base_script_definition = base->find(script_id_value());
  const auto* variant_script_definition = variant->find(script_id_value());
  TEST_CHECK(base_script_definition != nullptr);
  TEST_CHECK(variant_script_definition != nullptr);
  const auto* base_script = std::get_if<ScriptDefinition>(base_script_definition);
  const auto* variant_script = std::get_if<ScriptDefinition>(variant_script_definition);
  TEST_CHECK(base_script != nullptr);
  TEST_CHECK(variant_script != nullptr);
  TEST_CHECK(base_script->source == "scripts/probe.luau");
  TEST_CHECK(variant_script->label == "Replaced probe");
  TEST_CHECK(variant_script->source == "scripts/replaced.luau");
  TEST_CHECK(variant_script->entry == "replaced");
  TEST_CHECK((variant_script->requested_capabilities == std::vector<std::string>{"state.read", "state.write"}));

  ContentId event_id;
  TEST_OK(ContentId::parse("test.base:event.definition/go", event_id));
  const auto* base_event_definition = base->find(event_id);
  const auto* variant_event_definition = variant->find(event_id);
  TEST_CHECK(base_event_definition != nullptr);
  TEST_CHECK(variant_event_definition != nullptr);
  const auto* base_event = std::get_if<EventDefinition>(base_event_definition);
  const auto* variant_event = std::get_if<EventDefinition>(variant_event_definition);
  TEST_CHECK(base_event != nullptr);
  TEST_CHECK(variant_event != nullptr);
  TEST_CHECK(base_event->context == EventContextKind::campaign);
  TEST_CHECK(variant_event->label == "Replaced go");
  TEST_CHECK(variant_event->context == EventContextKind::actor);
  return true;
}

} // namespace

int main()
{
  if (!test_typed_validation_and_parse())
    return 1;
  if (!test_ingestion_and_canonical_roundtrip())
    return 1;
  if (!test_ingestion_rejections())
    return 1;
  if (!test_composition_replacement())
    return 1;
  std::cout << "m5-content: all checks passed\n";
  return 0;
}
