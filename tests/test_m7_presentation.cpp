#include "test_m3_common.hpp"

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/package.hpp>
#include <ct/content/presentation_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/presentation/presentation.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{

using ct::campaign::CampaignOptions;
using ct::campaign::CampaignSession;
using ct::content::ContentId;
using ct::content::ContentPackage;
using ct::content::ContentReference;
using ct::content::PresentationAnimationDefinition;
using ct::content::PresentationCapabilityRequirement;
using ct::content::PresentationSceneDefinition;
using ct::content::PresentationVisualDefinition;
using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;
using ct::presentation::DisplayItem;
using ct::presentation::DisplayItemKind;
using ct::presentation::HeadlessRecordingProvider;
using ct::presentation::NegotiationStatus;
using ct::presentation::PresentationEntityObservation;
using ct::presentation::PresentationFrame;
using ct::presentation::PresentationObservation;
using ct::presentation::PresentationOptions;
using ct::presentation::PresentationProvider;
using ct::presentation::PresentationSession;
using ct::presentation::ProviderCapability;
using ct::presentation::ProviderDeclaration;

constexpr std::string_view kCampaignId = "presentation.slice:campaign.definition/night_show";
constexpr std::string_view kShowId = "presentation.slice:presentation.show/starlight";
constexpr std::string_view kTextTitleId = "presentation.slice:presentation.text/title";

struct TemporaryDirectory final
{
  std::filesystem::path path{};

  explicit TemporaryDirectory(std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / ("ct_m7_presentation_" + std::string(name));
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

std::string read_text(const std::filesystem::path& path)
{
  std::ifstream stream(path, std::ios::binary);
  std::ostringstream buffer;
  buffer << stream.rdbuf();
  return buffer.str();
}

void write_text(const std::filesystem::path& path, std::string_view text)
{
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

void copy_tree(const std::filesystem::path& from, const std::filesystem::path& to)
{
  std::filesystem::copy(from, to,
                        std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
}

std::filesystem::path campaign_root()
{
  return std::filesystem::path(CT_M7_CAMPAIGN_ROOT);
}

std::string replace_once(std::string text, std::string_view from, std::string_view to)
{
  const std::size_t position = text.find(from);
  if (position == std::string::npos)
    return {};
  text.replace(position, from.size(), to);
  return text;
}

std::string remove_all_lines(std::string text, std::string_view line_prefix)
{
  std::string out;
  std::size_t start = 0;
  while (start <= text.size())
  {
    const std::size_t newline = text.find('\n', start);
    const std::size_t end = newline == std::string::npos ? text.size() : newline + 1u;
    const std::string_view line(text.data() + start, end - start);
    if (line.rfind(line_prefix, 0) != 0)
      out.append(line);
    if (newline == std::string::npos)
      break;
    start = end;
  }
  return out;
}

ProviderDeclaration full_declaration()
{
  ProviderDeclaration declaration;
  declaration.name = "fixture_full";
  for (const ct::presentation::CapabilityDescriptor& descriptor : ct::presentation::builtin_capabilities())
    declaration.capabilities.push_back(
      ProviderCapability{descriptor.token, descriptor.token == "modern.high_resolution" ? 2u : 1u});
  declaration.capabilities.push_back(ProviderCapability{"studio.parallax_boost", 1});
  return declaration;
}

ProviderDeclaration fallback_declaration()
{
  ProviderDeclaration declaration = full_declaration();
  declaration.name = "fixture_fallback";
  std::vector<ProviderCapability> kept;
  for (const ProviderCapability& capability : declaration.capabilities)
    if (capability.token != "modern.particles" && capability.token != "modern.dynamic_lighting")
      kept.push_back(capability);
  declaration.capabilities = std::move(kept);
  return declaration;
}

ProviderDeclaration minimal_declaration()
{
  ProviderDeclaration declaration;
  declaration.name = "fixture_minimal";
  for (const ct::presentation::CapabilityDescriptor& descriptor : ct::presentation::builtin_capabilities())
    if (descriptor.category == ct::presentation::CapabilityCategory::core ||
        descriptor.category == ct::presentation::CapabilityCategory::standardized)
      declaration.capabilities.push_back(ProviderCapability{descriptor.token, 1});
  return declaration;
}

ProviderDeclaration version_mismatch_declaration()
{
  ProviderDeclaration declaration = full_declaration();
  declaration.name = "fixture_old_resolution";
  for (ProviderCapability& capability : declaration.capabilities)
    if (capability.token == "modern.high_resolution")
      capability.version = 1;
  return declaration;
}

Status load_resolved(const std::filesystem::path& root, std::shared_ptr<const ResolvedContent>& out)
{
  ct::content_io::AuthoredContentSet set;
  Status status = ct::content_io::ingest_authored_content_directory(root, set);
  if (!status)
    return status;
  ContentId campaign;
  status = ContentId::parse(kCampaignId, campaign);
  if (!status)
    return status;
  return ct::content_io::resolve_authored_campaign(set.catalog, campaign, out);
}

Status create_campaign(const std::filesystem::path& root, PresentationProvider& provider, bool trace,
                       const std::string& locale, std::unique_ptr<CampaignSession>& out, bool grant_emit = true)
{
  std::shared_ptr<const ResolvedContent> resolved;
  Status status = load_resolved(root, resolved);
  if (!status)
    return status;
  ct::content_io::AuthoredContentSet set;
  status = ct::content_io::ingest_authored_content_directory(root, set);
  if (!status)
    return status;
  CampaignOptions options;
  options.enable_trace = trace;
  options.script_sources = set.script_sources;
  ContentId script;
  status = ContentId::parse("presentation.slice:script.definition/presenter", script);
  if (!status)
    return status;
  options.script_grants.clear();
  options.script_grants.push_back(
    ct::scripting::CapabilityGrant{script, grant_emit ? std::vector<std::string>{"presentation.emit", "time.read"}
                                                      : std::vector<std::string>{"time.read"}});
  options.presentation_provider = &provider;
  options.presentation_locale = locale;
  ContentId campaign;
  status = ContentId::parse(kCampaignId, campaign);
  if (!status)
    return status;
  return CampaignSession::create(resolved, campaign, 42, out, options);
}

Status run_demo(CampaignSession& session, bool emit_event = true)
{
  Status status;
  if (emit_event)
    status = session.submit_event("present_scene", std::nullopt);
  if (status)
    status = session.submit_input("begin_show");
  for (int step = 0; step < 4 && status; ++step)
  {
    status = session.prepare_field_move(ct::content::FieldDirection::east);
    if (status)
      status = session.advance();
  }
  if (status)
  {
    ct::field::FieldPlaceId camp;
    status = ct::field::FieldPlaceId::parse("camp", camp);
    if (status)
      status = session.prepare_field_handover(camp, 1, 1);
    if (status)
      status = session.advance();
  }
  return status;
}

PresentationObservation demo_observation(std::string scene_key = "camp")
{
  PresentationObservation observation;
  observation.logical_tick = 7;
  observation.scene_key = std::move(scene_key);
  PresentationEntityObservation leader;
  leader.id = "leader";
  leader.kind = "leader";
  leader.position = {32, 32};
  leader.state = "facing=east;steps=4";
  PresentationEntityObservation beacon;
  beacon.id = "beacon";
  beacon.kind = "object";
  beacon.position = {64, 48};
  beacon.state = "solid";
  observation.entities = {leader, beacon};
  return observation;
}

Status create_presentation_session(PresentationProvider& provider, PresentationOptions options,
                                   std::shared_ptr<const ResolvedContent>& resolved_out,
                                   std::unique_ptr<PresentationSession>& out)
{
  Status status = load_resolved(campaign_root(), resolved_out);
  if (!status)
    return status;
  ContentId show;
  status = ContentId::parse(kShowId, show);
  if (!status)
    return status;
  return PresentationSession::create(resolved_out, show, provider, std::move(options), out);
}

bool test_capability_catalog_and_negotiation()
{
  using namespace ct::presentation;
  TEST_CHECK(categorize_capability("core.color") == CapabilityCategory::core);
  TEST_CHECK(categorize_capability("standard.true_color") == CapabilityCategory::standardized);
  TEST_CHECK(categorize_capability("modern.parallax") == CapabilityCategory::optional);
  TEST_CHECK(categorize_capability("studio.custom_token") == CapabilityCategory::content_required);
  TEST_CHECK(std::string_view(to_string(CapabilityCategory::optional)) == "optional");
  TEST_CHECK(!builtin_capabilities().empty());
  TEST_OK(validate_capability_token("modern.high_resolution"));
  TEST_ERROR(validate_capability_token("Modern.High"), ErrorCategory::validation,
             "presentation.invalid_capability_token");
  TEST_ERROR(validate_capability_token("bad..token"), ErrorCategory::validation,
             "presentation.invalid_capability_token");

  ProviderDeclaration declaration = full_declaration();
  TEST_OK(normalize_and_validate_provider(declaration));
  const std::vector<PresentationCapabilityRequirement> requirements = {
    {"modern.parallax", 1, "", 1},
    {"modern.particles", 1, "standard.true_color", 1},
    {"studio.parallax_boost", 1, "", 1},
  };
  const NegotiationResult accepted = negotiate_capabilities(requirements, declaration);
  TEST_CHECK(accepted.accepted);
  TEST_CHECK(accepted.entries.size() == 3u);
  TEST_CHECK(accepted.entries[0].requirement.capability == "modern.parallax");
  TEST_CHECK(accepted.entries[2].requirement.capability == "studio.parallax_boost");
  const NegotiationResult repeated = negotiate_capabilities(requirements, declaration);
  TEST_CHECK(negotiation_text(accepted) == negotiation_text(repeated));
  TEST_CHECK(negotiation_fingerprint(accepted) == negotiation_fingerprint(repeated));
  TEST_OK(negotiation_status(accepted));

  ProviderDeclaration fallback = fallback_declaration();
  TEST_OK(normalize_and_validate_provider(fallback));
  const NegotiationResult explicit_fallback = negotiate_capabilities(requirements, fallback);
  TEST_CHECK(explicit_fallback.accepted);
  bool saw_fallback = false;
  for (const NegotiationEntry& entry : explicit_fallback.entries)
    if (entry.requirement.capability == "modern.particles")
    {
      TEST_CHECK(entry.status == NegotiationStatus::fallback);
      TEST_CHECK(entry.resolved_token == "standard.true_color");
      saw_fallback = true;
    }
  TEST_CHECK(saw_fallback);

  const std::vector<PresentationCapabilityRequirement> forced = {{"modern.particles", 1, "", 1}};
  ProviderDeclaration minimal = minimal_declaration();
  TEST_OK(normalize_and_validate_provider(minimal));
  const NegotiationResult missing = negotiate_capabilities(forced, minimal);
  TEST_CHECK(!missing.accepted);
  TEST_ERROR(negotiation_status(missing), ErrorCategory::unsupported, "presentation.capability_unsupported");

  ProviderDeclaration old = version_mismatch_declaration();
  TEST_OK(normalize_and_validate_provider(old));
  const NegotiationResult old_result = negotiate_capabilities({{"modern.high_resolution", 2, "", 1}}, old);
  TEST_CHECK(!old_result.accepted);
  TEST_ERROR(negotiation_status(old_result), ErrorCategory::unsupported, "presentation.capability_version_unsupported");

  ProviderDeclaration duplicate;
  duplicate.name = "duplicate";
  duplicate.capabilities = {ProviderCapability{"core.color", 1}, ProviderCapability{"core.color", 1}};
  TEST_ERROR(normalize_and_validate_provider(duplicate), ErrorCategory::validation, "presentation.invalid_provider");
  ProviderDeclaration empty_name;
  empty_name.name.clear();
  TEST_ERROR(normalize_and_validate_provider(empty_name), ErrorCategory::validation, "presentation.invalid_provider");
  return true;
}

bool test_content_validation_references_and_malformed()
{
  PresentationVisualDefinition visual;
  ContentId visual_id;
  TEST_OK(ContentId::parse("test.fixture:presentation.visual/bad", visual_id));
  visual.id = visual_id;
  visual.label = "Bad visual";
  visual.kind = ct::content::PresentationVisualKind::sprite;
  visual.width = 0;
  visual.height = 4;
  visual.color_mode = ct::content::PresentationColorMode::indexed;
  visual.palette = {"112233"};
  TEST_ERROR(ct::content::validate_new_presentation_definition(visual), ErrorCategory::validation,
             "content.invalid_presentation_definition");

  PresentationSceneDefinition scene;
  ContentId scene_id;
  TEST_OK(ContentId::parse("test.fixture:presentation.scene/bad", scene_id));
  scene.id = scene_id;
  scene.label = "Bad scene";
  ct::content::PresentationLayerDefinition layer;
  layer.name = "sky";
  ContentReference visual_ref;
  TEST_OK(ContentId::parse("test.fixture:presentation.visual/bad", visual_ref.target));
  ct::content::ContentFamily visual_family;
  TEST_OK(ct::content::parse_content_family("presentation.visual", visual_family));
  visual_ref.expected_family = visual_family;
  layer.visual = visual_ref;
  scene.layers = {layer};
  scene.backdrop_color = "102030";
  scene.requirements = {PresentationCapabilityRequirement{"modern.parallax", 0, "", 1}};
  TEST_ERROR(ct::content::validate_new_presentation_definition(scene), ErrorCategory::validation,
             "content.invalid_presentation_definition");
  scene.requirements = {PresentationCapabilityRequirement{"modern.parallax", 1, "modern.parallax", 1}};
  TEST_ERROR(ct::content::validate_new_presentation_definition(scene), ErrorCategory::validation,
             "content.invalid_presentation_definition");
  scene.requirements = {PresentationCapabilityRequirement{"modern.parallax", 1, "standard.true_color", 1}};
  TEST_OK(ct::content::validate_new_presentation_definition(scene));

  TemporaryDirectory missing_reference("missing_reference");
  copy_tree(campaign_root(), missing_reference.path);
  std::string text = read_text(missing_reference.path / "presentation_slice.ctpkg");
  write_text(missing_reference.path / "presentation_slice.ctpkg",
             replace_once(text, "visual presentation.slice:presentation.visual/backdrop",
                          "visual presentation.slice:presentation.visual/missing"));
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_CHECK(!load_resolved(missing_reference.path, resolved).is_ok());

  TemporaryDirectory wrong_family("wrong_family");
  copy_tree(campaign_root(), wrong_family.path);
  write_text(wrong_family.path / "presentation_slice.ctpkg",
             replace_once(text, "scene presentation.slice:presentation.scene/parallax_stage",
                          "scene presentation.slice:presentation.visual/backdrop"));
  TEST_CHECK(!load_resolved(wrong_family.path, resolved).is_ok());

  TemporaryDirectory malformed("malformed");
  copy_tree(campaign_root(), malformed.path);
  write_text(malformed.path / "presentation_slice.ctpkg",
             replace_once(text, "representation sequence", "representation unknown"));
  TEST_ERROR(load_resolved(malformed.path, resolved), ErrorCategory::malformed_input, "content_io.invalid_field");

  TemporaryDirectory missing_end("missing_end");
  copy_tree(campaign_root(), missing_end.path);
  std::string broken = text;
  while (!broken.empty() && (broken.back() == '\n' || broken.back() == '\r'))
    broken.pop_back();
  if (broken.size() >= 3u)
    broken.erase(broken.size() - 3u);
  write_text(missing_end.path / "presentation_slice.ctpkg", broken + "\n");
  TEST_ERROR(load_resolved(missing_end.path, resolved), ErrorCategory::malformed_input, "content_io.missing_field");
  return true;
}

bool test_composition_and_canonical_serialization()
{
  const std::string base_text = read_text(campaign_root() / "presentation_slice.ctpkg");
  ContentPackage base_package;
  TEST_OK(ct::content_io::parse_package_text(base_text, "presentation_slice.ctpkg", base_package));
  std::string canonical_first;
  TEST_OK(ct::content_io::serialize_package_canonical(base_package, canonical_first));
  ContentPackage reparsed;
  TEST_OK(ct::content_io::parse_package_text(canonical_first, "canonical.ctpkg", reparsed));
  std::string canonical_second;
  TEST_OK(ct::content_io::serialize_package_canonical(reparsed, canonical_second));
  TEST_CHECK(canonical_first == canonical_second);
  TEST_CHECK(canonical_first.find("requirement modern.high_resolution 2") != std::string::npos);

  constexpr std::string_view kOverride = R"PKG(format ct-authored-content-v1
package presentation_override
version 1.0.0
contributor fixture_team
namespace presentation.override
dependency presentation_slice =1.0.0
operation presentation.slice:presentation.text/title replace
  label "Override title"
  key show_title
  family menu
  default_locale en
  default_text "Override Stage"
  fallback_locale en
  font presentation.slice:presentation.font/small_latin
  alignment center
  max_width 24
  max_lines 1
  requirement core.text 1
  requirement modern.multi_locale 1
end
)PKG";
  ContentPackage override_package;
  TEST_OK(ct::content_io::parse_package_text(kOverride, "override.ctpkg", override_package));
  ct::content::PackageCatalog catalog;
  TEST_OK(catalog.add(base_package));
  TEST_OK(catalog.add(override_package));
  ct::content::ContentProfile profile;
  profile.name = "override_profile";
  profile.packages = {base_package.id, override_package.id};
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(ct::content::resolve_content(catalog, profile, resolved));
  ContentId title;
  TEST_OK(ContentId::parse(kTextTitleId, title));
  const auto* text = std::get_if<ct::content::PresentationTextDefinition>(resolved->find(title));
  TEST_CHECK(text != nullptr);
  TEST_CHECK(text != nullptr && text->default_text == "Override Stage");
  TEST_CHECK(resolved->find(title) != nullptr);
  return true;
}

bool test_session_evaluation_and_determinism()
{
  ProviderDeclaration declaration = full_declaration();
  HeadlessRecordingProvider provider(declaration, 64);
  std::shared_ptr<const ResolvedContent> resolved;
  std::unique_ptr<PresentationSession> session;
  TEST_OK(create_presentation_session(provider, PresentationOptions{"en", {}}, resolved, session));
  TEST_CHECK(session->negotiation().accepted);
  TEST_CHECK(session->provider_name() == "fixture_full");
  TEST_CHECK(session->locale() == "en");
  TEST_CHECK(session->fallback_entries().empty());

  PresentationObservation observation = demo_observation();
  PresentationFrame frame_zero;
  TEST_OK(session->evaluate(observation, 0, frame_zero));
  TEST_CHECK(frame_zero.scene_epoch == 1u);
  TEST_CHECK(frame_zero.transition.kind == "fade");
  TEST_CHECK(frame_zero.transition.progress_permille == 0);
  TEST_CHECK(frame_zero.display_list.size() == 16u);
  for (std::size_t index = 1; index < frame_zero.display_list.size(); ++index)
  {
    const DisplayItem& first = frame_zero.display_list[index - 1u];
    const DisplayItem& second = frame_zero.display_list[index];
    TEST_CHECK(std::tie(first.order, first.kind, first.source, first.resource, first.state) <=
               std::tie(second.order, second.kind, second.source, second.resource, second.state));
  }
  const auto find_item = [](const PresentationFrame& frame, std::string_view source) -> const DisplayItem*
  {
    for (const DisplayItem& item : frame.display_list)
      if (item.source == source)
        return &item;
    return nullptr;
  };
  const DisplayItem* sky = find_item(frame_zero, "sky");
  TEST_CHECK(sky != nullptr && sky->position.x == 0 && sky->position.y == 0);
  const DisplayItem* hills = find_item(frame_zero, "far_hills");
  TEST_CHECK(hills != nullptr && hills->position.x == -80 && hills->position.y == -5);
  TEST_CHECK(hills != nullptr && hills->effect == "palette_cycle" && hills->effect_param1 == 1);
  const DisplayItem* aura = find_item(frame_zero, "aura");
  TEST_CHECK(aura != nullptr && aura->clipped && aura->blend == "add" && aura->effect == "particles");
  const DisplayItem* leader = find_item(frame_zero, "leader");
  TEST_CHECK(leader != nullptr && leader->position.x == -96 && leader->position.y == 6);
  TEST_CHECK(leader != nullptr && leader->animation_frame == 0u);
  TEST_CHECK(leader != nullptr && leader->resource == "presentation.slice:presentation.visual/hero");
  TEST_CHECK(leader != nullptr && leader->state == "facing=east;steps=4");
  const DisplayItem* beacon = find_item(frame_zero, "beacon");
  TEST_CHECK(beacon != nullptr && beacon->state == "solid" && beacon->position.x == 64 && beacon->position.y == 22);
  TEST_CHECK(frame_zero.ui.focus == "menu");
  TEST_CHECK(frame_zero.ui.selected == "menu");
  TEST_CHECK(frame_zero.ui.focusable.size() == 2u);

  PresentationFrame frame_four;
  TEST_OK(session->evaluate(observation, 4, frame_four));
  TEST_CHECK(frame_four.transition.progress_permille == 1000);
  TEST_CHECK(frame_four.scene_epoch == 1u);
  const DisplayItem* leader_four = find_item(frame_four, "leader");
  TEST_CHECK(leader_four != nullptr && leader_four->animation_frame == 1u);
  TEST_CHECK(leader_four != nullptr && leader_four->resource == "presentation.slice:presentation.visual/hero_alt");
  TEST_CHECK(frame_four.audio.active_music == "presentation.slice:presentation.audio/theme");
  TEST_CHECK(frame_four.audio.music_gain == 220);
  TEST_CHECK(frame_four.audio.active_sfx == "presentation.slice:presentation.audio/chime");
  TEST_CHECK(frame_four.timeline.size() == 7u);
  TEST_CHECK(frame_four.timeline[0].tick == 0u && frame_four.timeline[0].applied);
  TEST_CHECK(!frame_four.timeline[2].applied);
  for (std::size_t index = 1; index < frame_four.timeline.size(); ++index)
    TEST_CHECK(frame_four.timeline[index - 1u].tick <= frame_four.timeline[index].tick);

  PresentationFrame frame_twelve;
  TEST_OK(session->evaluate(observation, 12, frame_twelve));
  TEST_CHECK(frame_twelve.audio.active_music == "presentation.slice:presentation.audio/theme");
  TEST_CHECK(frame_twelve.audio.music_gain == 120);
  TEST_CHECK(frame_twelve.audio.active_sfx == "presentation.slice:presentation.audio/chime");
  PresentationFrame frame_eighteen;
  TEST_OK(session->evaluate(observation, 18, frame_eighteen));
  TEST_CHECK(frame_eighteen.audio.active_music.empty());
  TEST_CHECK(frame_eighteen.audio.active_sfx == "presentation.slice:presentation.audio/rumble");
  TEST_CHECK(frame_eighteen.audio.music_gain == 120);

  PresentationObservation updated = observation;
  updated.entities[0].position = {48, 32};
  updated.entities[1].state = "open";
  PresentationFrame moved;
  TEST_OK(session->evaluate(updated, 4, moved));
  const DisplayItem* moved_leader = find_item(moved, "leader");
  TEST_CHECK(moved_leader != nullptr && moved_leader->position.x == -80);
  const DisplayItem* open_beacon = find_item(moved, "beacon");
  TEST_CHECK(open_beacon != nullptr && open_beacon->state == "open");

  HeadlessRecordingProvider fresh_provider(declaration, 64);
  std::unique_ptr<PresentationSession> fresh_session;
  TEST_OK(create_presentation_session(fresh_provider, PresentationOptions{"en", {}}, resolved, fresh_session));
  PresentationFrame fresh_frame;
  TEST_OK(fresh_session->evaluate(updated, 4, fresh_frame));
  HeadlessRecordingProvider repeat_provider(declaration, 64);
  std::unique_ptr<PresentationSession> repeat_session;
  TEST_OK(create_presentation_session(repeat_provider, PresentationOptions{"en", {}}, resolved, repeat_session));
  PresentationFrame repeated;
  TEST_OK(repeat_session->evaluate(updated, 4, repeated));
  TEST_CHECK(ct::presentation::frame_text(fresh_frame) == ct::presentation::frame_text(repeated));
  TEST_CHECK(ct::presentation::frame_fingerprint(fresh_frame) == ct::presentation::frame_fingerprint(repeated));
  TEST_CHECK(moved.signals.empty());
  TEST_CHECK(ct::presentation::frame_text(moved).find("signal ") == std::string::npos);
  TEST_CHECK(provider.frames().size() == 5u);
  return true;
}

bool test_locale_font_fallback_and_diagnostics()
{
  ProviderDeclaration declaration = full_declaration();
  HeadlessRecordingProvider provider(declaration, 64);
  std::shared_ptr<const ResolvedContent> resolved;
  std::unique_ptr<PresentationSession> session_fr;
  TEST_OK(create_presentation_session(provider, PresentationOptions{"fr", {}}, resolved, session_fr));
  PresentationObservation observation = demo_observation();
  PresentationFrame frame_fr;
  TEST_OK(session_fr->evaluate(observation, 0, frame_fr));
  bool found_title = false;
  bool found_dialogue = false;
  for (const auto& text : frame_fr.texts)
  {
    if (text.key == "show_title")
    {
      found_title = true;
      TEST_CHECK(text.locale == "fr");
      TEST_CHECK(text.text == "Scène Étoilée");
      TEST_CHECK(text.family == "menu");
      TEST_CHECK(!text.fallback_used);
      TEST_CHECK(text.font_fallback_used);
      TEST_CHECK(text.font.canonical() == "presentation.slice:presentation.font/display_fallback");
    }
    if (text.key == "guide_line")
    {
      found_dialogue = true;
      TEST_CHECK(text.family == "dialogue");
      TEST_CHECK(text.text == "Bienvenue, voyageur.");
      TEST_CHECK(!text.font_fallback_used);
    }
    if (text.key == "help_line")
      TEST_CHECK(text.family == "help");
  }
  TEST_CHECK(found_title && found_dialogue);

  HeadlessRecordingProvider provider_de(declaration, 64);
  std::unique_ptr<PresentationSession> session_de;
  TEST_OK(create_presentation_session(provider_de, PresentationOptions{"de", {}}, resolved, session_de));
  PresentationFrame frame_de;
  TEST_OK(session_de->evaluate(observation, 0, frame_de));
  for (const auto& text : frame_de.texts)
  {
    TEST_CHECK(text.locale == "en");
    TEST_CHECK(text.fallback_used);
    TEST_CHECK(text.text == "Starlight Stage" || text.text == "Welcome, traveler." ||
               text.text == "Use left and right to browse.");
  }

  TemporaryDirectory glyph_dir("glyph_missing");
  copy_tree(campaign_root(), glyph_dir.path);
  std::string text = read_text(glyph_dir.path / "presentation_slice.ctpkg");
  write_text(glyph_dir.path / "presentation_slice.ctpkg",
             replace_once(text, "default_text \"Starlight Stage\"", "default_text \"Starlight Star\""));
  std::string edited = read_text(glyph_dir.path / "presentation_slice.ctpkg");
  edited = replace_once(edited, "default_text \"Starlight Star\"", "default_text \"Starlight \xE2\x98\x85\"");
  write_text(glyph_dir.path / "presentation_slice.ctpkg", edited);
  std::shared_ptr<const ResolvedContent> glyph_resolved;
  TEST_OK(load_resolved(glyph_dir.path, glyph_resolved));
  HeadlessRecordingProvider glyph_provider(declaration, 16);
  ContentId show;
  TEST_OK(ContentId::parse(kShowId, show));
  std::unique_ptr<PresentationSession> glyph_session;
  TEST_OK(
    PresentationSession::create(glyph_resolved, show, glyph_provider, PresentationOptions{"en", {}}, glyph_session));
  PresentationFrame glyph_frame;
  TEST_ERROR(glyph_session->evaluate(observation, 0, glyph_frame), ErrorCategory::validation,
             "presentation.glyph_unavailable");

  TemporaryDirectory locale_dir("locale_missing");
  copy_tree(campaign_root(), locale_dir.path);
  std::string locale_text = read_text(locale_dir.path / "presentation_slice.ctpkg");
  locale_text = remove_all_lines(std::move(locale_text), "  entry fr ");
  std::string without_text_fallback = remove_all_lines(locale_text, "  fallback_locale en\n");
  const std::string with_show_fallback =
    replace_once(without_text_fallback, "  default_locale en\n  requirement modern.multi_locale 1",
                 "  default_locale en\n  fallback_locale fr\n  requirement modern.multi_locale 1");
  write_text(locale_dir.path / "presentation_slice.ctpkg", with_show_fallback);
  std::shared_ptr<const ResolvedContent> locale_resolved;
  TEST_OK(load_resolved(locale_dir.path, locale_resolved));
  HeadlessRecordingProvider locale_provider(declaration, 16);
  std::unique_ptr<PresentationSession> locale_session;
  TEST_OK(
    PresentationSession::create(locale_resolved, show, locale_provider, PresentationOptions{"de", {}}, locale_session));
  PresentationFrame locale_frame;
  TEST_ERROR(locale_session->evaluate(observation, 0, locale_frame), ErrorCategory::validation,
             "presentation.locale_unavailable");
  return true;
}

bool test_providers_limits_isolation_and_stale_rejection()
{
  ProviderDeclaration full = full_declaration();
  ProviderDeclaration fallback = fallback_declaration();
  ProviderDeclaration minimal = minimal_declaration();
  ProviderDeclaration old = version_mismatch_declaration();
  std::shared_ptr<const ResolvedContent> resolved;

  {
    HeadlessRecordingProvider provider_min(minimal, 8);
    std::unique_ptr<PresentationSession> session;
    TEST_ERROR(create_presentation_session(provider_min, PresentationOptions{"en", {}}, resolved, session),
               ErrorCategory::unsupported, "presentation.capability_unsupported");
  }
  {
    HeadlessRecordingProvider provider_old(old, 8);
    std::unique_ptr<PresentationSession> session;
    TEST_ERROR(create_presentation_session(provider_old, PresentationOptions{"en", {}}, resolved, session),
               ErrorCategory::unsupported, "presentation.capability_version_unsupported");
  }
  HeadlessRecordingProvider full_provider(full, 8);
  HeadlessRecordingProvider fallback_provider(fallback, 8);
  std::unique_ptr<PresentationSession> full_session;
  std::unique_ptr<PresentationSession> fallback_session;
  TEST_OK(create_presentation_session(full_provider, PresentationOptions{"en", {}}, resolved, full_session));
  TEST_OK(create_presentation_session(fallback_provider, PresentationOptions{"en", {}}, resolved, fallback_session));
  TEST_CHECK(full_session->negotiation().accepted);
  TEST_CHECK(fallback_session->negotiation().accepted);
  TEST_CHECK(!fallback_session->fallback_entries().empty());
  TEST_CHECK(full_session->fallback_entries().empty());
  const PresentationObservation observation = demo_observation();
  PresentationFrame full_frame;
  PresentationFrame fallback_frame;
  TEST_OK(full_session->evaluate(observation, 4, full_frame));
  TEST_OK(fallback_session->evaluate(observation, 4, fallback_frame));
  TEST_CHECK(ct::presentation::frame_fingerprint(full_frame) == ct::presentation::frame_fingerprint(fallback_frame));
  TEST_CHECK(ct::presentation::frame_text(full_frame) == ct::presentation::frame_text(fallback_frame));
  TEST_CHECK(full_provider.digest() == fallback_provider.digest());
  TEST_CHECK(full_session->evaluation_count() == 1u);
  TEST_CHECK(fallback_session->evaluation_count() == 1u);

  {
    HeadlessRecordingProvider limited_provider(full, 8);
    PresentationOptions options;
    options.locale = "en";
    options.limits.max_display_items = 3;
    std::unique_ptr<PresentationSession> session;
    TEST_OK(create_presentation_session(limited_provider, options, resolved, session));
    PresentationFrame frame;
    TEST_ERROR(session->evaluate(observation, 0, frame), ErrorCategory::resource_exhausted,
               "presentation.limit_exceeded");
  }
  {
    HeadlessRecordingProvider tiny_provider(full, 1);
    std::unique_ptr<PresentationSession> session;
    TEST_OK(create_presentation_session(tiny_provider, PresentationOptions{"en", {}}, resolved, session));
    PresentationFrame first;
    PresentationFrame second;
    TEST_OK(session->evaluate(observation, 0, first));
    TEST_ERROR(session->evaluate(observation, 1, second), ErrorCategory::resource_exhausted,
               "presentation.limit_exceeded");
  }
  {
    ProviderDeclaration duplicate = full;
    duplicate.capabilities.push_back(duplicate.capabilities.front());
    HeadlessRecordingProvider bad_provider(duplicate, 8);
    std::unique_ptr<PresentationSession> session;
    TEST_ERROR(create_presentation_session(bad_provider, PresentationOptions{"en", {}}, resolved, session),
               ErrorCategory::validation, "presentation.invalid_provider");
  }
  {
    PresentationObservation invalid_focus = observation;
    invalid_focus.focused_element = "missing";
    PresentationFrame frame;
    TEST_ERROR(full_session->evaluate(invalid_focus, 5, frame), ErrorCategory::validation,
               "presentation.unknown_focus");
    invalid_focus.focused_element = "panel";
    TEST_ERROR(full_session->evaluate(invalid_focus, 5, frame), ErrorCategory::validation,
               "presentation.invalid_focus");
    PresentationObservation too_many = observation;
    for (int index = 0; index < 300; ++index)
      too_many.entities.push_back(
        PresentationEntityObservation{"extra" + std::to_string(index), "actor", {0, 0}, "", true});
    PresentationOptions options;
    options.locale = "en";
    options.limits.max_observation_entities = 8;
    HeadlessRecordingProvider limit_provider(full, 8);
    std::unique_ptr<PresentationSession> limited_session;
    TEST_OK(create_presentation_session(limit_provider, options, resolved, limited_session));
    TEST_ERROR(limited_session->evaluate(too_many, 0, frame), ErrorCategory::resource_exhausted,
               "presentation.limit_exceeded");
  }

  PresentationFrame camp_frame;
  TEST_OK(full_session->evaluate(observation, 6, camp_frame));
  PresentationObservation shrine = demo_observation("shrine");
  PresentationFrame shrine_frame;
  TEST_OK(full_session->evaluate(shrine, 7, shrine_frame));
  TEST_CHECK(shrine_frame.scene_epoch == 2u);
  TEST_CHECK(full_session->scene_history().size() == 1u);
  TEST_CHECK(full_session->scene_history().front().scene_key == "camp");
  TEST_CHECK(full_session->scene_history().front().epoch == 1u);
  TEST_CHECK(full_provider.retired_scenes().size() == 1u);
  TEST_ERROR(full_provider.present(camp_frame), ErrorCategory::refused, "presentation.stale_scene");
  PresentationFrame shrine_again;
  TEST_OK(full_session->evaluate(shrine, 8, shrine_again));
  TEST_CHECK(shrine_again.scene_epoch == 2u);
  TEST_OK(full_session->retire());
  TEST_CHECK(full_session->retired());
  TEST_CHECK(full_session->scene_history().size() == 2u);
  TEST_CHECK(full_provider.retired_scenes().size() == 2u);
  PresentationFrame refused;
  TEST_ERROR(full_session->evaluate(shrine, 9, refused), ErrorCategory::refused, "presentation.session_retired");
  TEST_OK(full_session->retire());

  PresentationFrame other_frame;
  TEST_OK(fallback_session->evaluate(observation, 9, other_frame));
  TEST_CHECK(fallback_session->scene_history().empty());
  TEST_CHECK(fallback_session->evaluation_count() == 2u);
  TEST_CHECK(!fallback_session->retired());
  return true;
}

bool test_campaign_integration_script_invariance_and_edits()
{
  ProviderDeclaration full = full_declaration();
  ProviderDeclaration fallback = fallback_declaration();
  HeadlessRecordingProvider provider_off(full, 64);
  HeadlessRecordingProvider provider_on(full, 64);
  HeadlessRecordingProvider provider_fallback(fallback, 64);
  HeadlessRecordingProvider provider_ungranted(full, 64);
  std::unique_ptr<CampaignSession> session_off;
  std::unique_ptr<CampaignSession> session_on;
  std::unique_ptr<CampaignSession> session_fallback;
  std::unique_ptr<CampaignSession> session_ungranted;
  TEST_OK(create_campaign(campaign_root(), provider_off, false, "en", session_off));
  TEST_OK(create_campaign(campaign_root(), provider_on, true, "en", session_on));
  TEST_OK(create_campaign(campaign_root(), provider_fallback, false, "en", session_fallback));
  TEST_OK(create_campaign(campaign_root(), provider_ungranted, false, "en", session_ungranted, false));
  TEST_CHECK(session_off->presentation_session() != nullptr);
  TEST_CHECK(session_off->last_presentation_frame().has_value());
  TEST_OK(run_demo(*session_off));
  TEST_OK(run_demo(*session_on));
  TEST_OK(run_demo(*session_fallback));
  TEST_OK(run_demo(*session_ungranted));
  TEST_OK(session_off->submit_input("finish_show"));
  TEST_OK(session_on->submit_input("finish_show"));
  TEST_OK(session_fallback->submit_input("finish_show"));
  TEST_OK(session_ungranted->submit_input("finish_show"));
  TEST_CHECK(session_off->semantic_fingerprint() == session_on->semantic_fingerprint());
  TEST_CHECK(session_off->simulation().state_fingerprint() == session_on->simulation().state_fingerprint());
  TEST_CHECK(session_off->semantic_fingerprint() == session_fallback->semantic_fingerprint());
  TEST_CHECK(session_off->simulation().state_fingerprint() == session_fallback->simulation().state_fingerprint());
  TEST_CHECK(session_off->last_presentation_frame().has_value());
  TEST_CHECK(session_on->last_presentation_frame().has_value());
  TEST_CHECK(session_fallback->last_presentation_frame().has_value());
  TEST_CHECK(ct::presentation::frame_fingerprint(*session_off->last_presentation_frame()) ==
             ct::presentation::frame_fingerprint(*session_on->last_presentation_frame()));
  TEST_CHECK(ct::presentation::frame_fingerprint(*session_off->last_presentation_frame()) ==
             ct::presentation::frame_fingerprint(*session_fallback->last_presentation_frame()));
  TEST_CHECK(provider_off.digest() == provider_on.digest());
  TEST_CHECK(provider_off.digest() == provider_fallback.digest());
  TEST_CHECK(session_off->presentation_session()->scene_history().size() == 2u);
  TEST_CHECK(session_off->presentation_session()->scene_history()[0].scene_key == "camp");
  TEST_CHECK(session_off->presentation_session()->scene_history()[1].scene_key == "shrine");
  TEST_CHECK(session_off->last_presentation_frame()->ui.focus == "help");
  TEST_CHECK(session_off->last_presentation_frame()->signals.empty());
  bool saw_recorded_signals = false;
  for (const PresentationFrame& frame : provider_off.frames())
    if (!frame.signals.empty())
      saw_recorded_signals = true;
  TEST_CHECK(saw_recorded_signals);
  TEST_CHECK(session_off->last_presentation_frame()->audio.active_music ==
             "presentation.slice:presentation.audio/theme");
  const std::vector<ct::scripting::EventContextInfo> granted_contexts = session_off->event_contexts();
  TEST_CHECK(granted_contexts.size() == 1u);
  TEST_CHECK(granted_contexts.front().state == ct::scripting::ContextState::completed);
  const std::vector<ct::scripting::EventContextInfo> denied_contexts = session_ungranted->event_contexts();
  TEST_CHECK(denied_contexts.size() == 1u);
  TEST_CHECK(denied_contexts.front().state == ct::scripting::ContextState::failed);
  TEST_CHECK(denied_contexts.front().diagnostic_code == "capability.denied");
  TEST_CHECK(session_ungranted->last_presentation_frame()->ui.focus == "menu");
  TEST_CHECK(session_ungranted->last_presentation_frame()->signals.empty());

  TemporaryDirectory old_api("old_api");
  copy_tree(campaign_root(), old_api.path);
  std::string api_text = read_text(old_api.path / "presentation_slice.ctpkg");
  write_text(old_api.path / "presentation_slice.ctpkg", replace_once(api_text, "host_api 3", "host_api 2"));
  HeadlessRecordingProvider provider_api(full, 8);
  std::unique_ptr<CampaignSession> session_api;
  TEST_ERROR(create_campaign(old_api.path, provider_api, false, "en", session_api), ErrorCategory::validation,
             "script.invalid_content");

  TemporaryDirectory edited("authored_edit");
  copy_tree(campaign_root(), edited.path);
  std::string edited_text = read_text(edited.path / "presentation_slice.ctpkg");
  edited_text = replace_once(edited_text, "default_text \"Starlight Stage\"", "default_text \"Midnight Stage\"");
  edited_text = replace_once(edited_text, "entry 0 play_music presentation.slice:presentation.audio/theme 220 0 true",
                             "entry 0 play_music presentation.slice:presentation.audio/theme 140 0 true");
  write_text(edited.path / "presentation_slice.ctpkg", edited_text);
  HeadlessRecordingProvider provider_edited(full, 64);
  std::unique_ptr<CampaignSession> session_edited;
  TEST_OK(create_campaign(edited.path, provider_edited, false, "en", session_edited));
  TEST_OK(run_demo(*session_edited));
  TEST_OK(session_edited->submit_input("finish_show"));
  TEST_CHECK(session_edited->last_presentation_frame().has_value());
  TEST_CHECK(session_edited->last_presentation_frame()->audio.music_gain == 140);
  bool found_edited_title = false;
  for (const auto& text : session_edited->last_presentation_frame()->texts)
    if (text.key == "show_title")
    {
      found_edited_title = true;
      TEST_CHECK(text.text == "Midnight Stage");
    }
  TEST_CHECK(found_edited_title);
  TEST_CHECK(ct::presentation::frame_fingerprint(*session_edited->last_presentation_frame()) !=
             ct::presentation::frame_fingerprint(*session_off->last_presentation_frame()));
  TEST_CHECK(session_edited->outcome() == session_off->outcome());
  TEST_CHECK(session_edited->current_stage() == session_off->current_stage());
  TEST_CHECK(session_edited->counters().size() == session_off->counters().size());
  TEST_CHECK(session_edited->counters().front().value == session_off->counters().front().value);
  TEST_CHECK(session_edited->transition_count() == session_off->transition_count());

  HeadlessRecordingProvider provider_repeat(full, 64);
  std::unique_ptr<CampaignSession> session_repeat;
  TEST_OK(create_campaign(campaign_root(), provider_repeat, false, "en", session_repeat));
  TEST_OK(run_demo(*session_repeat));
  TEST_OK(session_repeat->submit_input("finish_show"));
  TEST_CHECK(provider_repeat.digest() == provider_off.digest());
  TEST_CHECK(session_repeat->semantic_fingerprint() == session_off->semantic_fingerprint());
  TEST_CHECK(ct::presentation::frame_fingerprint(*session_repeat->last_presentation_frame()) ==
             ct::presentation::frame_fingerprint(*session_off->last_presentation_frame()));
  return true;
}

} // namespace

int main()
{
  if (!test_capability_catalog_and_negotiation())
    return 1;
  if (!test_content_validation_references_and_malformed())
    return 1;
  if (!test_composition_and_canonical_serialization())
    return 1;
  if (!test_session_evaluation_and_determinism())
    return 1;
  if (!test_locale_font_fallback_and_diagnostics())
    return 1;
  if (!test_providers_limits_isolation_and_stale_rejection())
    return 1;
  if (!test_campaign_integration_script_invariance_and_edits())
    return 1;
  std::cout << "m7-presentation: all checks passed\n";
  return 0;
}
