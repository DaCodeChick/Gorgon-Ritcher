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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::campaign::CampaignLifecycle;
using ct::campaign::CampaignOptions;
using ct::campaign::CampaignSession;
using ct::content::CampaignDefinition;
using ct::content::CampaignOutcomeDefinition;
using ct::content::CampaignStageDefinition;
using ct::content::ContentId;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::PackageCatalog;
using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;

constexpr std::string_view kBaseCampaign = "aurora.expedition:campaign.definition/aurora_expedition";
constexpr std::string_view kStormCampaign = "aurora.stormwatch:campaign.definition/storm_watch";

std::string read_text(const std::filesystem::path& path)
{
  std::ifstream stream(path, std::ios::binary);
  if (!stream)
    return {};
  std::string content;
  stream.seekg(0, std::ios::end);
  const std::streamoff size = stream.tellg();
  if (size > 0)
    content.resize(static_cast<std::size_t>(size));
  stream.seekg(0, std::ios::beg);
  if (!content.empty())
    stream.read(content.data(), static_cast<std::streamsize>(content.size()));
  return content;
}

struct TemporaryDirectory final
{
  std::filesystem::path path{};

  explicit TemporaryDirectory(std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / ("ct_m4_" + std::string(name));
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
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::filesystem::path demo_root()
{
  return std::filesystem::path(CT_M4_CAMPAIGN_ROOT);
}

Status load_campaign(const std::filesystem::path& root, std::string_view campaign_text,
                     std::shared_ptr<const ResolvedContent>& out)
{
  ct::content_io::AuthoredContentSet set;
  Status status = ct::content_io::ingest_authored_content_directory(root, set);
  if (!status)
    return status;
  ContentId campaign_id;
  status = ContentId::parse(campaign_text, campaign_id);
  if (!status)
    return status;
  return ct::content_io::resolve_authored_campaign(set.catalog, campaign_id, out);
}

bool test_demo_ingestion_and_canonical_roundtrip()
{
  ct::content_io::AuthoredContentSet set;
  TEST_OK(ct::content_io::ingest_authored_content_directory(demo_root(), set));
  TEST_CHECK(set.files.size() == 2u);
  TEST_CHECK(set.files[0].relative_path == "base.ctpkg");
  TEST_CHECK(set.files[1].relative_path == "storm_watch.ctpkg");
  TEST_CHECK(set.catalog.packages().size() == 2u);

  for (const ct::content_io::AuthoredContentFile& file : set.files)
  {
    std::string canonical;
    TEST_OK(ct::content_io::serialize_package_canonical(file.package, canonical));
    TEST_CHECK(canonical.starts_with("format ct-authored-content-v1\n"));
    ContentPackage reparsed;
    TEST_OK(ct::content_io::parse_package_text(canonical, "canonical.ctpkg", reparsed));
    TEST_CHECK(reparsed == file.package);
    std::string canonical_again;
    TEST_OK(ct::content_io::serialize_package_canonical(reparsed, canonical_again));
    TEST_CHECK(canonical_again == canonical);

    std::string crlf = canonical;
    std::string crlf_text;
    crlf_text.reserve(crlf.size() + 64u);
    for (const char character : crlf)
    {
      if (character == '\n')
        crlf_text.push_back('\r');
      crlf_text.push_back(character);
    }
    ContentPackage crlf_package;
    TEST_OK(ct::content_io::parse_package_text(crlf_text, "crlf.ctpkg", crlf_package));
    TEST_CHECK(crlf_package == file.package);
  }
  return true;
}

bool test_parse_rejections_and_limits()
{
  const std::string base_text = read_text(demo_root() / "base.ctpkg");
  TEST_CHECK(!base_text.empty());

  ContentPackage out;
  TEST_ERROR(
    ct::content_io::parse_package_text("not-a-format\n", "bad.ctpkg", out, ct::content_io::AuthoredContentLimits{}),
    ErrorCategory::malformed_input, "content_io.invalid_format");
  TEST_ERROR(ct::content_io::parse_package_text("format ct-authored-content-v1\npackage a\npackage b\n", "bad.ctpkg",
                                                out, ct::content_io::AuthoredContentLimits{}),
             ErrorCategory::malformed_input, "content_io.duplicate_field");
  TEST_ERROR(ct::content_io::parse_package_text("format ct-authored-content-v1\nunknown x\n", "bad.ctpkg", out,
                                                ct::content_io::AuthoredContentLimits{}),
             ErrorCategory::malformed_input, "content_io.unknown_construct");
  TEST_ERROR(ct::content_io::parse_package_text(std::string("format ct-authored-content-v1\n# bad \xFF\xFE\n"),
                                                "bad.ctpkg", out, ct::content_io::AuthoredContentLimits{}),
             ErrorCategory::malformed_input, "content_io.invalid_text");
  TEST_ERROR(ct::content_io::parse_package_text("format ct-authored-content-v1\n# control \x01\n", "bad.ctpkg", out,
                                                ct::content_io::AuthoredContentLimits{}),
             ErrorCategory::malformed_input, "content_io.invalid_text");

  std::string unknown_stage_field = base_text;
  const std::string needle = "  label \"Tidal shore\"";
  const std::size_t position = unknown_stage_field.find(needle);
  TEST_CHECK(position != std::string::npos);
  unknown_stage_field.insert(position, "  mystery value\n");
  TEST_ERROR(
    ct::content_io::parse_package_text(unknown_stage_field, "bad.ctpkg", out, ct::content_io::AuthoredContentLimits{}),
    ErrorCategory::malformed_input, "content_io.unknown_construct");

  std::string unknown_condition = base_text;
  const std::size_t condition_position = unknown_condition.find("condition flag_equals");
  TEST_CHECK(condition_position != std::string::npos);
  unknown_condition.replace(condition_position, std::string("condition flag_equals").size(), "condition flag_magic");
  TEST_ERROR(
    ct::content_io::parse_package_text(unknown_condition, "bad.ctpkg", out, ct::content_io::AuthoredContentLimits{}),
    ErrorCategory::malformed_input, "content_io.unknown_construct");

  ct::content_io::AuthoredContentLimits tiny_line;
  tiny_line.max_line_length = 8;
  TEST_ERROR(ct::content_io::parse_package_text(base_text, "base.ctpkg", out, tiny_line),
             ErrorCategory::resource_exhausted, "content_io.limit_exceeded");

  ct::content_io::AuthoredContentLimits tiny_depth;
  tiny_depth.max_block_depth = 1;
  TEST_CHECK(!ct::content_io::parse_package_text(base_text, "base.ctpkg", out, tiny_depth));
  TEST_CHECK(out.id.valid() == false);
  return true;
}

bool test_resolution_composition_and_provenance()
{
  std::shared_ptr<const ResolvedContent> base;
  std::shared_ptr<const ResolvedContent> variant;
  TEST_OK(load_campaign(demo_root(), kBaseCampaign, base));
  TEST_OK(load_campaign(demo_root(), kStormCampaign, variant));
  TEST_CHECK(base->revision() != variant->revision());
  TEST_CHECK(base->profile_name() == "aurora_expedition");
  TEST_CHECK(variant->profile_name() == "aurora_expedition");
  TEST_CHECK(base->packages().size() == 1u);
  TEST_CHECK(variant->packages().size() == 2u);

  ContentId fork_id;
  ContentId climb_id;
  ContentId ford_id;
  ContentId shelter_id;
  ContentId river_outcome_id;
  TEST_OK(ContentId::parse("aurora.expedition:campaign.stage/fork", fork_id));
  TEST_OK(ContentId::parse("aurora.expedition:campaign.stage/summit_ridge", climb_id));
  TEST_OK(ContentId::parse("aurora.expedition:campaign.stage/river_bank", ford_id));
  TEST_OK(ContentId::parse("aurora.expedition:campaign.outcome/river_passage", river_outcome_id));
  TEST_OK(ContentId::parse("aurora.stormwatch:campaign.outcome/storm_shelter", shelter_id));

  const auto* base_fork_definition = base->find(fork_id);
  const auto* variant_fork_definition = variant->find(fork_id);
  TEST_CHECK(base_fork_definition != nullptr);
  TEST_CHECK(variant_fork_definition != nullptr);
  const auto* base_fork = std::get_if<CampaignStageDefinition>(base_fork_definition);
  const auto* variant_fork = std::get_if<CampaignStageDefinition>(variant_fork_definition);
  TEST_CHECK(base_fork != nullptr);
  TEST_CHECK(variant_fork != nullptr);
  TEST_CHECK(base_fork->transitions.size() == 2u);
  TEST_CHECK(variant_fork->transitions.size() == 3u);
  bool base_has_shelter = false;
  bool variant_has_shelter = false;
  for (const auto& transition : base_fork->transitions)
    base_has_shelter = base_has_shelter || transition.input == "shelter";
  for (const auto& transition : variant_fork->transitions)
    variant_has_shelter = variant_has_shelter || transition.input == "shelter";
  TEST_CHECK(!base_has_shelter);
  TEST_CHECK(variant_has_shelter);

  const auto* base_outcome_definition = base->find(river_outcome_id);
  const auto* variant_outcome_definition = variant->find(river_outcome_id);
  TEST_CHECK(base_outcome_definition != nullptr);
  TEST_CHECK(variant_outcome_definition != nullptr);
  const auto* base_outcome = std::get_if<CampaignOutcomeDefinition>(base_outcome_definition);
  const auto* variant_outcome = std::get_if<CampaignOutcomeDefinition>(variant_outcome_definition);
  TEST_CHECK(base_outcome != nullptr);
  TEST_CHECK(variant_outcome != nullptr);
  TEST_CHECK(base_outcome->success);
  TEST_CHECK(!variant_outcome->success);
  TEST_CHECK(base_outcome->label != variant_outcome->label);
  TEST_CHECK(variant->find(shelter_id) != nullptr);
  TEST_CHECK(base->find(shelter_id) == nullptr);

  const auto* variant_provenance = variant->provenance(river_outcome_id);
  TEST_CHECK(variant_provenance != nullptr);
  TEST_CHECK(variant_provenance->history.size() == 2u);
  TEST_CHECK(variant_provenance->history[0].contributor.value() == "aurora_team");
  TEST_CHECK(variant_provenance->history[0].operation == ct::content::CompositionHistoryOperation::add);
  TEST_CHECK(variant_provenance->history[1].contributor.value() == "storm_author");
  TEST_CHECK(variant_provenance->history[1].operation == ct::content::CompositionHistoryOperation::replace);
  TEST_CHECK(variant_provenance->history[1].package.value() == "aurora_storm_watch");
  return true;
}

bool test_overlay_composition_and_conflict()
{
  const std::string base_text = read_text(demo_root() / "base.ctpkg");
  const std::string overlay_text = R"(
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
  ContentPackage base_package;
  TEST_OK(ct::content_io::parse_package_text(base_text, "base.ctpkg", base_package));
  ContentPackage patch_package;
  TEST_OK(ct::content_io::parse_package_text(overlay_text, "patch.ctpkg", patch_package));
  PackageCatalog catalog;
  TEST_OK(catalog.add(base_package));
  TEST_OK(catalog.add(patch_package));

  ContentProfile profile;
  profile.name = "aurora_expedition";
  ct::content::PackageId base_id;
  TEST_OK(ct::content::parse_package_id("aurora_expedition", base_id));
  ct::content::PackageId patch_id;
  TEST_OK(ct::content::parse_package_id("aurora_patch", patch_id));
  profile.packages = {base_id, patch_id};
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(ct::content::resolve_content(catalog, profile, resolved));
  ContentId fork_id;
  ContentId outcome_id;
  TEST_OK(ContentId::parse("aurora.expedition:campaign.stage/fork", fork_id));
  TEST_OK(ContentId::parse("aurora.expedition:campaign.outcome/river_passage", outcome_id));
  const auto* fork = std::get_if<CampaignStageDefinition>(resolved->find(fork_id));
  const auto* outcome = std::get_if<CampaignOutcomeDefinition>(resolved->find(outcome_id));
  TEST_CHECK(fork != nullptr);
  TEST_CHECK(outcome != nullptr);
  TEST_CHECK(fork->label == "Renamed fork");
  TEST_CHECK(!outcome->success);
  const auto* provenance = resolved->provenance(outcome_id);
  TEST_CHECK(provenance != nullptr);
  TEST_CHECK(provenance->history.size() == 2u);
  TEST_CHECK(provenance->history[1].contributor.value() == "patch_author");
  TEST_CHECK(provenance->history[1].operation == ct::content::CompositionHistoryOperation::overlay);

  const std::string conflict_a_text = R"(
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
  const std::string conflict_b_text = R"(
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
  PackageCatalog conflict_catalog;
  TEST_OK(conflict_catalog.add(base_package));
  ContentPackage conflict_a;
  ContentPackage conflict_b;
  TEST_OK(ct::content_io::parse_package_text(conflict_a_text, "a.ctpkg", conflict_a));
  TEST_OK(ct::content_io::parse_package_text(conflict_b_text, "b.ctpkg", conflict_b));
  TEST_OK(conflict_catalog.add(conflict_a));
  TEST_OK(conflict_catalog.add(conflict_b));
  ContentProfile conflict_profile;
  conflict_profile.name = "aurora_expedition";
  ct::content::PackageId conflict_a_id;
  ct::content::PackageId conflict_b_id;
  TEST_OK(ct::content::parse_package_id("conflict_a", conflict_a_id));
  TEST_OK(ct::content::parse_package_id("conflict_b", conflict_b_id));
  conflict_profile.packages = {base_id, conflict_a_id, conflict_b_id};
  std::shared_ptr<const ResolvedContent> conflict_resolved;
  TEST_ERROR(ct::content::resolve_content(conflict_catalog, conflict_profile, conflict_resolved),
             ErrorCategory::validation, "content.composition_conflict");
  TEST_CHECK(conflict_resolved == nullptr);
  return true;
}

bool test_content_edit_without_recompile()
{
  const std::string original_text = read_text(demo_root() / "base.ctpkg");
  TEST_CHECK(!original_text.empty());

  std::string weakened = original_text;
  const std::string effect_needle = "effect counter_add aurora.expedition:campaign.counter/supplies 3";
  const std::size_t effect_position = weakened.find(effect_needle);
  TEST_CHECK(effect_position != std::string::npos);
  weakened.replace(effect_position, effect_needle.size(),
                   "effect counter_add aurora.expedition:campaign.counter/supplies 1");

  ContentPackage weakened_package;
  TEST_OK(ct::content_io::parse_package_text(weakened, "weakened.ctpkg", weakened_package));
  PackageCatalog weakened_catalog;
  TEST_OK(weakened_catalog.add(weakened_package));
  ContentId campaign_id;
  TEST_OK(ContentId::parse(kBaseCampaign, campaign_id));
  std::shared_ptr<const ResolvedContent> weakened_content;
  TEST_OK(ct::content_io::resolve_authored_campaign(weakened_catalog, campaign_id, weakened_content));
  std::unique_ptr<CampaignSession> weakened_session;
  TEST_OK(CampaignSession::create(weakened_content, campaign_id, 42, weakened_session));
  TEST_OK(weakened_session->submit_input("scout_tide"));
  TEST_OK(weakened_session->submit_input("gather"));
  TEST_CHECK(weakened_session->current_stage().canonical() == "aurora.expedition:campaign.stage/trailhead");
  const std::uint64_t fingerprint_before = weakened_session->semantic_fingerprint();
  TEST_ERROR(weakened_session->submit_input("prepare"), ErrorCategory::refused, "campaign.condition_unmet");
  TEST_CHECK(weakened_session->semantic_fingerprint() == fingerprint_before);
  TEST_CHECK(weakened_session->transition_count() == 2u);

  std::string raised = original_text;
  const std::string bootstrap_needle = "initial_counter aurora.expedition:campaign.counter/supplies 1";
  const std::size_t bootstrap_position = raised.find(bootstrap_needle);
  TEST_CHECK(bootstrap_position != std::string::npos);
  raised.replace(bootstrap_position, bootstrap_needle.size(),
                 "initial_counter aurora.expedition:campaign.counter/supplies 4");
  ContentPackage raised_package;
  TEST_OK(ct::content_io::parse_package_text(raised, "raised.ctpkg", raised_package));
  PackageCatalog raised_catalog;
  TEST_OK(raised_catalog.add(raised_package));
  std::shared_ptr<const ResolvedContent> raised_content;
  TEST_OK(ct::content_io::resolve_authored_campaign(raised_catalog, campaign_id, raised_content));
  TEST_CHECK(raised_content->revision() != weakened_content->revision());
  std::unique_ptr<CampaignSession> raised_session;
  TEST_OK(CampaignSession::create(raised_content, campaign_id, 42, raised_session));
  TEST_OK(raised_session->submit_input("scout_tide"));
  TEST_OK(raised_session->submit_input("gather"));
  TEST_CHECK(raised_session->current_stage().canonical() == "aurora.expedition:campaign.stage/trailhead");
  TEST_OK(raised_session->submit_input("prepare"));
  TEST_CHECK(raised_session->current_stage().canonical() == "aurora.expedition:campaign.stage/fork");
  TEST_CHECK(raised_session->lifecycle() == CampaignLifecycle::active);
  return true;
}

bool test_invalid_resolved_definitions_and_path_independence()
{
  std::shared_ptr<const ResolvedContent> repo_base;
  TEST_OK(load_campaign(demo_root(), kBaseCampaign, repo_base));

  TemporaryDirectory copied("path_copy");
  std::error_code ec;
  std::filesystem::copy_file(demo_root() / "base.ctpkg", copied.path / "base.ctpkg",
                             std::filesystem::copy_options::overwrite_existing, ec);
  TEST_CHECK(!ec);
  std::filesystem::copy_file(demo_root() / "storm_watch.ctpkg", copied.path / "storm_watch.ctpkg",
                             std::filesystem::copy_options::overwrite_existing, ec);
  TEST_CHECK(!ec);
  std::shared_ptr<const ResolvedContent> copied_base;
  std::shared_ptr<const ResolvedContent> copied_variant;
  TEST_OK(load_campaign(copied.path, kBaseCampaign, copied_base));
  TEST_OK(load_campaign(copied.path, kStormCampaign, copied_variant));
  TEST_CHECK(copied_base->revision() == repo_base->revision());
  TEST_CHECK(copied_base->semantic_fingerprint() == repo_base->semantic_fingerprint());

  ContentId base_id;
  TEST_OK(ContentId::parse(kBaseCampaign, base_id));
  std::shared_ptr<const ResolvedContent> copied_variant_again;
  TEST_OK(load_campaign(copied.path, kStormCampaign, copied_variant_again));
  TEST_CHECK(copied_variant_again->revision() == copied_variant->revision());

  const std::string base_text = read_text(demo_root() / "base.ctpkg");
  std::string missing_target = base_text;
  const std::string target_needle = "target aurora.expedition:campaign.stage/trailhead";
  const std::size_t target_position = missing_target.find(target_needle);
  TEST_CHECK(target_position != std::string::npos);
  missing_target.replace(target_position, target_needle.size(), "target aurora.expedition:campaign.stage/nowhere");
  ContentPackage missing_package;
  TEST_OK(ct::content_io::parse_package_text(missing_target, "missing.ctpkg", missing_package));
  PackageCatalog missing_catalog;
  TEST_OK(missing_catalog.add(missing_package));
  std::shared_ptr<const ResolvedContent> missing_content;
  const Status missing_status = ct::content_io::resolve_authored_campaign(missing_catalog, base_id, missing_content);
  TEST_CHECK(!missing_status);
  TEST_CHECK(missing_content == nullptr);
  TEST_CHECK(missing_status.diagnostics().front().code.starts_with("content."));

  std::string out_of_range = base_text;
  const std::string initial_needle = "initial_counter aurora.expedition:campaign.counter/supplies 1";
  const std::size_t initial_position = out_of_range.find(initial_needle);
  TEST_CHECK(initial_position != std::string::npos);
  out_of_range.replace(initial_position, initial_needle.size(),
                       "initial_counter aurora.expedition:campaign.counter/supplies 99");
  ContentPackage range_package;
  const Status parse_status = ct::content_io::parse_package_text(out_of_range, "range.ctpkg", range_package);
  if (parse_status)
  {
    PackageCatalog range_catalog;
    TEST_OK(range_catalog.add(range_package));
    std::shared_ptr<const ResolvedContent> range_content;
    const Status resolve_status = ct::content_io::resolve_authored_campaign(range_catalog, base_id, range_content);
    TEST_CHECK(!resolve_status);
    TEST_CHECK(range_content == nullptr);
  }
  else
  {
    TEST_CHECK(parse_status.diagnostics().front().code.starts_with("content"));
  }

  ContentId missing_campaign_id;
  TEST_OK(ContentId::parse("aurora.expedition:campaign.definition/missing", missing_campaign_id));
  ct::content_io::AuthoredContentSet set;
  TEST_OK(ct::content_io::ingest_authored_content_directory(demo_root(), set));
  std::shared_ptr<const ResolvedContent> absent;
  TEST_ERROR(ct::content_io::resolve_authored_campaign(set.catalog, missing_campaign_id, absent),
             ErrorCategory::validation, "content.missing_campaign");
  TEST_CHECK(absent == nullptr);
  return true;
}

bool test_ingestion_security_and_limits()
{
  TemporaryDirectory root("ingest_security");
  const std::string base_text = read_text(demo_root() / "base.ctpkg");

  write_text(root.path / "base.ctpkg", base_text);
  write_text(root.path / "notes.txt", "ignored non-package file");
  ct::content_io::AuthoredContentSet set;
  TEST_OK(ct::content_io::ingest_authored_content_directory(root.path, set));
  TEST_CHECK(set.files.size() == 1u);

  const std::filesystem::path outside = root.path.parent_path() / "ct_m4_outside_package.ctpkg";
  write_text(outside, base_text);
  std::error_code ec;
  std::filesystem::remove(outside, ec);
  write_text(outside, base_text);
  ec.clear();
  std::filesystem::create_symlink(outside, root.path / "linked.ctpkg", ec);
  TEST_CHECK(!ec);
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(root.path, set), ErrorCategory::validation,
             "content_io.symlink_rejected");
  std::filesystem::remove_all(root.path);
  std::filesystem::create_directories(root.path);
  write_text(root.path / "base.ctpkg", base_text);

  std::filesystem::remove(root.path.parent_path() / "ct_m4_linked_root", ec);
  ec.clear();
  std::filesystem::create_symlink(root.path, root.path.parent_path() / "ct_m4_linked_root", ec);
  if (!ec)
  {
    TEST_ERROR(ct::content_io::ingest_authored_content_directory(root.path.parent_path() / "ct_m4_linked_root", set),
               ErrorCategory::validation, "content_io.symlink_rejected");
    std::filesystem::remove(root.path.parent_path() / "ct_m4_linked_root", ec);
  }
  std::filesystem::remove(outside, ec);

  ct::content_io::AuthoredContentLimits byte_limit;
  byte_limit.max_file_bytes = 16;
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(root.path, set, byte_limit),
             ErrorCategory::resource_exhausted, "content_io.limit_exceeded");

  ct::content_io::AuthoredContentLimits line_limit;
  line_limit.max_line_length = 4;
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(root.path, set, line_limit),
             ErrorCategory::resource_exhausted, "content_io.limit_exceeded");

  TemporaryDirectory nested("ingest_nested");
  std::filesystem::create_directories(nested.path / "a" / "b");
  write_text(nested.path / "a" / "b" / "base.ctpkg", base_text);
  ct::content_io::AuthoredContentLimits depth_limit;
  depth_limit.max_directory_depth = 1;
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(nested.path, set, depth_limit),
             ErrorCategory::resource_exhausted, "content_io.limit_exceeded");

  TemporaryDirectory duplicates("ingest_duplicates");
  write_text(duplicates.path / "one.ctpkg", base_text);
  write_text(duplicates.path / "two.ctpkg", base_text);
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(duplicates.path, set), ErrorCategory::validation,
             "content.duplicate_package");
  ct::content_io::AuthoredContentLimits file_limit;
  file_limit.max_files = 1;
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(duplicates.path, set, file_limit),
             ErrorCategory::resource_exhausted, "content_io.limit_exceeded");

  TemporaryDirectory malformed("ingest_malformed");
  write_text(malformed.path / "bad.ctpkg", "format ct-authored-content-v1\nunknown x\n");
  const Status malformed_status = ct::content_io::ingest_authored_content_directory(malformed.path, set);
  TEST_CHECK(!malformed_status);
  TEST_CHECK(malformed_status.diagnostics().front().code.starts_with("content_io."));

  TEST_ERROR(ct::content_io::ingest_authored_content_directory(root.path / "missing", set), ErrorCategory::validation,
             "content_io.io_error");
  TEST_ERROR(ct::content_io::ingest_authored_content_directory(root.path / "base.ctpkg", set),
             ErrorCategory::validation, "content_io.invalid_root");
  return true;
}

} // namespace

int main()
{
  if (!test_demo_ingestion_and_canonical_roundtrip())
    return 1;
  if (!test_parse_rejections_and_limits())
    return 1;
  if (!test_resolution_composition_and_provenance())
    return 1;
  if (!test_overlay_composition_and_conflict())
    return 1;
  if (!test_content_edit_without_recompile())
    return 1;
  if (!test_invalid_resolved_definitions_and_path_independence())
    return 1;
  if (!test_ingestion_security_and_limits())
    return 1;
  std::cout << "m4-authored-content: all checks passed\n";
  return 0;
}
