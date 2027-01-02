#include "test_file_support.hpp"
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

using TestSupport::CopyTree;
using TestSupport::ReadText;
using TestSupport::ReplaceOnce;
using TestSupport::TemporaryDirectory;
using TestSupport::WriteText;

namespace
{

using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignSession;
using CT::Content::ContentID;
using CT::Content::ContentPackage;
using CT::Content::ContentReference;
using CT::Content::PresentationAnimationDefinition;
using CT::Content::PresentationCapabilityRequirement;
using CT::Content::PresentationSceneDefinition;
using CT::Content::PresentationVisualDefinition;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Presentation::DisplayItem;
using CT::Presentation::DisplayItemKind;
using CT::Presentation::HeadlessRecordingProvider;
using CT::Presentation::NegotiationStatus;
using CT::Presentation::PresentationEntityObservation;
using CT::Presentation::PresentationFrame;
using CT::Presentation::PresentationObservation;
using CT::Presentation::PresentationOptions;
using CT::Presentation::PresentationProvider;
using CT::Presentation::PresentationSession;
using CT::Presentation::ProviderCapability;
using CT::Presentation::ProviderDeclaration;

constexpr std::string_view CampaignID = "presentation.slice:campaign.definition/night_show";
constexpr std::string_view ShowID = "presentation.slice:presentation.show/starlight";
constexpr std::string_view TextTitleID = "presentation.slice:presentation.text/title";

std::filesystem::path CampaignRoot()
{
  return std::filesystem::path(CT_M7_CAMPAIGN_ROOT);
}

std::string RemoveAllLines(std::string text, std::string_view linePrefix)
{
  std::string out;
  std::size_t start = 0;
  while (start <= text.size())
  {
    const std::size_t newline = text.find('\n', start);
    const std::size_t end = newline == std::string::npos ? text.size() : newline + 1u;
    const std::string_view line(text.data() + start, end - start);
    if (line.rfind(linePrefix, 0) != 0)
      out.append(line);
    if (newline == std::string::npos)
      break;
    start = end;
  }
  return out;
}

ProviderDeclaration FullDeclaration()
{
  ProviderDeclaration declaration;
  declaration.name = "fixture_full";
  for (const CT::Presentation::CapabilityDescriptor& descriptor : CT::Presentation::BuiltinCapabilities())
    declaration.capabilities.push_back(
      ProviderCapability{descriptor.token, descriptor.token == "modern.high_resolution" ? 2u : 1u});
  declaration.capabilities.push_back(ProviderCapability{"studio.parallax_boost", 1});
  return declaration;
}

ProviderDeclaration FallbackDeclaration()
{
  ProviderDeclaration declaration = FullDeclaration();
  declaration.name = "fixture_fallback";
  std::vector<ProviderCapability> kept;
  for (const ProviderCapability& capability : declaration.capabilities)
    if (capability.token != "modern.particles" && capability.token != "modern.dynamic_lighting")
      kept.push_back(capability);
  declaration.capabilities = std::move(kept);
  return declaration;
}

ProviderDeclaration MinimalDeclaration()
{
  ProviderDeclaration declaration;
  declaration.name = "fixture_minimal";
  for (const CT::Presentation::CapabilityDescriptor& descriptor : CT::Presentation::BuiltinCapabilities())
    if (descriptor.category == CT::Presentation::CapabilityCategory::Core ||
        descriptor.category == CT::Presentation::CapabilityCategory::Standardized)
      declaration.capabilities.push_back(ProviderCapability{descriptor.token, 1});
  return declaration;
}

ProviderDeclaration VersionMismatchDeclaration()
{
  ProviderDeclaration declaration = FullDeclaration();
  declaration.name = "fixture_old_resolution";
  for (ProviderCapability& capability : declaration.capabilities)
    if (capability.token == "modern.high_resolution")
      capability.version = 1;
  return declaration;
}

Status LoadResolved(const std::filesystem::path& root, std::shared_ptr<const ResolvedContent>& out)
{
  CT::ContentIO::AuthoredContentSet set;
  Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set);
  if (!status)
    return status;
  ContentID campaign;
  status = ContentID::Parse(CampaignID, campaign);
  if (!status)
    return status;
  return CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaign, out);
}

Status CreateCampaign(const std::filesystem::path& root, PresentationProvider& provider, bool trace,
                      const std::string& locale, std::unique_ptr<CampaignSession>& out, bool grantEmit = true)
{
  std::shared_ptr<const ResolvedContent> resolved;
  Status status = LoadResolved(root, resolved);
  if (!status)
    return status;
  CT::ContentIO::AuthoredContentSet set;
  status = CT::ContentIO::IngestAuthoredContentDirectory(root, set);
  if (!status)
    return status;
  CampaignOptions options;
  options.enableTrace = trace;
  options.scriptSources = set.scriptSources;
  ContentID script;
  status = ContentID::Parse("presentation.slice:script.definition/presenter", script);
  if (!status)
    return status;
  options.scriptGrants.clear();
  options.scriptGrants.push_back(
    CT::Scripting::CapabilityGrant{script, grantEmit ? std::vector<std::string>{"presentation.emit", "time.read"}
                                                     : std::vector<std::string>{"time.read"}});
  options.presentationProvider = &provider;
  options.presentationLocale = locale;
  ContentID campaign;
  status = ContentID::Parse(CampaignID, campaign);
  if (!status)
    return status;
  return CampaignSession::Create(resolved, campaign, 42, out, options);
}

Status RunDemo(CampaignSession& session, bool emitEvent = true)
{
  Status status;
  if (emitEvent)
    status = session.SubmitEvent("present_scene", std::nullopt);
  if (status)
    status = session.SubmitInput("begin_show");
  for (int step = 0; step < 4 && status; ++step)
  {
    status = session.PrepareFieldMove(CT::Content::FieldDirection::East);
    if (status)
      status = session.Advance();
  }
  if (status)
  {
    CT::Field::FieldPlaceID camp;
    status = CT::Field::FieldPlaceID::Parse("camp", camp);
    if (status)
      status = session.PrepareFieldHandover(camp, 1, 1);
    if (status)
      status = session.Advance();
  }
  return status;
}

PresentationObservation DemoObservation(std::string sceneKey = "camp")
{
  PresentationObservation observation;
  observation.logicalTick = 7;
  observation.sceneKey = std::move(sceneKey);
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

Status CreatePresentationSession(PresentationProvider& provider, PresentationOptions options,
                                 std::shared_ptr<const ResolvedContent>& resolvedOut,
                                 std::unique_ptr<PresentationSession>& out)
{
  Status status = LoadResolved(CampaignRoot(), resolvedOut);
  if (!status)
    return status;
  ContentID show;
  status = ContentID::Parse(ShowID, show);
  if (!status)
    return status;
  return PresentationSession::Create(resolvedOut, show, provider, std::move(options), out);
}

bool TestCapabilityCatalogAndNegotiation()
{
  using namespace CT::Presentation;
  TEST_CHECK(CategorizeCapability("core.color") == CapabilityCategory::Core);
  TEST_CHECK(CategorizeCapability("standard.true_color") == CapabilityCategory::Standardized);
  TEST_CHECK(CategorizeCapability("modern.parallax") == CapabilityCategory::Optional);
  TEST_CHECK(CategorizeCapability("studio.custom_token") == CapabilityCategory::ContentRequired);
  TEST_CHECK(std::string_view(ToString(CapabilityCategory::Optional)) == "optional");
  TEST_CHECK(!BuiltinCapabilities().empty());
  TEST_OK(ValidateCapabilityToken("modern.high_resolution"));
  TEST_ERROR(ValidateCapabilityToken("Modern.High"), ErrorCategory::Validation,
             "presentation.invalid_capability_token");
  TEST_ERROR(ValidateCapabilityToken("bad..token"), ErrorCategory::Validation, "presentation.invalid_capability_token");

  ProviderDeclaration declaration = FullDeclaration();
  TEST_OK(NormalizeAndValidateProvider(declaration));
  const std::vector<PresentationCapabilityRequirement> requirements = {
    {"modern.parallax", 1, "", 1},
    {"modern.particles", 1, "standard.true_color", 1},
    {"studio.parallax_boost", 1, "", 1},
  };
  const NegotiationResult accepted = NegotiateCapabilities(requirements, declaration);
  TEST_CHECK(accepted.accepted);
  TEST_CHECK(accepted.entries.size() == 3u);
  TEST_CHECK(accepted.entries[0].requirement.capability == "modern.parallax");
  TEST_CHECK(accepted.entries[2].requirement.capability == "studio.parallax_boost");
  const NegotiationResult repeated = NegotiateCapabilities(requirements, declaration);
  TEST_CHECK(NegotiationText(accepted) == NegotiationText(repeated));
  TEST_CHECK(NegotiationFingerprint(accepted) == NegotiationFingerprint(repeated));
  TEST_OK(ValidateNegotiationStatus(accepted));

  ProviderDeclaration fallback = FallbackDeclaration();
  TEST_OK(NormalizeAndValidateProvider(fallback));
  const NegotiationResult explicitFallback = NegotiateCapabilities(requirements, fallback);
  TEST_CHECK(explicitFallback.accepted);
  bool sawFallback = false;
  for (const NegotiationEntry& entry : explicitFallback.entries)
    if (entry.requirement.capability == "modern.particles")
    {
      TEST_CHECK(entry.status == NegotiationStatus::Fallback);
      TEST_CHECK(entry.resolvedToken == "standard.true_color");
      sawFallback = true;
    }
  TEST_CHECK(sawFallback);

  const std::vector<PresentationCapabilityRequirement> forced = {{"modern.particles", 1, "", 1}};
  ProviderDeclaration minimal = MinimalDeclaration();
  TEST_OK(NormalizeAndValidateProvider(minimal));
  const NegotiationResult missing = NegotiateCapabilities(forced, minimal);
  TEST_CHECK(!missing.accepted);
  TEST_ERROR(ValidateNegotiationStatus(missing), ErrorCategory::Unsupported, "presentation.capability_unsupported");

  ProviderDeclaration old = VersionMismatchDeclaration();
  TEST_OK(NormalizeAndValidateProvider(old));
  const NegotiationResult oldResult = NegotiateCapabilities({{"modern.high_resolution", 2, "", 1}}, old);
  TEST_CHECK(!oldResult.accepted);
  TEST_ERROR(ValidateNegotiationStatus(oldResult), ErrorCategory::Unsupported,
             "presentation.capability_version_unsupported");

  ProviderDeclaration duplicate;
  duplicate.name = "duplicate";
  duplicate.capabilities = {ProviderCapability{"core.color", 1}, ProviderCapability{"core.color", 1}};
  TEST_ERROR(NormalizeAndValidateProvider(duplicate), ErrorCategory::Validation, "presentation.invalid_provider");
  ProviderDeclaration emptyName;
  emptyName.name.clear();
  TEST_ERROR(NormalizeAndValidateProvider(emptyName), ErrorCategory::Validation, "presentation.invalid_provider");
  return true;
}

bool TestContentValidationReferencesAndMalformed()
{
  PresentationVisualDefinition visual;
  ContentID visualID;
  TEST_OK(ContentID::Parse("test.fixture:presentation.visual/bad", visualID));
  visual.id = visualID;
  visual.label = "Bad visual";
  visual.kind = CT::Content::PresentationVisualKind::Sprite;
  visual.width = 0;
  visual.height = 4;
  visual.colorMode = CT::Content::PresentationColorMode::Indexed;
  visual.palette = {"112233"};
  TEST_ERROR(CT::Content::ValidateNewPresentationDefinition(visual), ErrorCategory::Validation,
             "content.invalid_presentation_definition");

  PresentationSceneDefinition scene;
  ContentID sceneID;
  TEST_OK(ContentID::Parse("test.fixture:presentation.scene/bad", sceneID));
  scene.id = sceneID;
  scene.label = "Bad scene";
  CT::Content::PresentationLayerDefinition layer;
  layer.name = "sky";
  ContentReference visualRef;
  TEST_OK(ContentID::Parse("test.fixture:presentation.visual/bad", visualRef.target));
  CT::Content::ContentFamily visualFamily;
  TEST_OK(CT::Content::ParseContentFamily("presentation.visual", visualFamily));
  visualRef.expectedFamily = visualFamily;
  layer.visual = visualRef;
  scene.layers = {layer};
  scene.backdropColor = "102030";
  scene.requirements = {PresentationCapabilityRequirement{"modern.parallax", 0, "", 1}};
  TEST_ERROR(CT::Content::ValidateNewPresentationDefinition(scene), ErrorCategory::Validation,
             "content.invalid_presentation_definition");
  scene.requirements = {PresentationCapabilityRequirement{"modern.parallax", 1, "modern.parallax", 1}};
  TEST_ERROR(CT::Content::ValidateNewPresentationDefinition(scene), ErrorCategory::Validation,
             "content.invalid_presentation_definition");
  scene.requirements = {PresentationCapabilityRequirement{"modern.parallax", 1, "standard.true_color", 1}};
  TEST_OK(CT::Content::ValidateNewPresentationDefinition(scene));

  TemporaryDirectory missingReference("ct_m7_presentation", "missing_reference");
  CopyTree(CampaignRoot(), missingReference.path);
  std::string text = ReadText(missingReference.path / "presentation_slice.ctpkg");
  WriteText(missingReference.path / "presentation_slice.ctpkg",
            ReplaceOnce(text, "visual presentation.slice:presentation.visual/backdrop",
                        "visual presentation.slice:presentation.visual/missing"));
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_CHECK(!LoadResolved(missingReference.path, resolved).IsOk());

  TemporaryDirectory wrongFamily("ct_m7_presentation", "wrong_family");
  CopyTree(CampaignRoot(), wrongFamily.path);
  WriteText(wrongFamily.path / "presentation_slice.ctpkg",
            ReplaceOnce(text, "scene presentation.slice:presentation.scene/parallax_stage",
                        "scene presentation.slice:presentation.visual/backdrop"));
  TEST_CHECK(!LoadResolved(wrongFamily.path, resolved).IsOk());

  TemporaryDirectory malformed("ct_m7_presentation", "malformed");
  CopyTree(CampaignRoot(), malformed.path);
  WriteText(malformed.path / "presentation_slice.ctpkg",
            ReplaceOnce(text, "representation sequence", "representation unknown"));
  TEST_ERROR(LoadResolved(malformed.path, resolved), ErrorCategory::MalformedInput, "content_io.invalid_field");

  TemporaryDirectory missingEnd("ct_m7_presentation", "missing_end");
  CopyTree(CampaignRoot(), missingEnd.path);
  std::string broken = text;
  while (!broken.empty() && (broken.back() == '\n' || broken.back() == '\r'))
    broken.pop_back();
  if (broken.size() >= 3u)
    broken.erase(broken.size() - 3u);
  WriteText(missingEnd.path / "presentation_slice.ctpkg", broken + "\n");
  TEST_ERROR(LoadResolved(missingEnd.path, resolved), ErrorCategory::MalformedInput, "content_io.missing_field");
  return true;
}

bool TestCompositionAndCanonicalSerialization()
{
  const std::string baseText = ReadText(CampaignRoot() / "presentation_slice.ctpkg");
  ContentPackage basePackage;
  TEST_OK(CT::ContentIO::ParsePackageText(baseText, "presentation_slice.ctpkg", basePackage));
  std::string canonicalFirst;
  TEST_OK(CT::ContentIO::SerializePackageCanonical(basePackage, canonicalFirst));
  ContentPackage reparsed;
  TEST_OK(CT::ContentIO::ParsePackageText(canonicalFirst, "canonical.ctpkg", reparsed));
  std::string canonicalSecond;
  TEST_OK(CT::ContentIO::SerializePackageCanonical(reparsed, canonicalSecond));
  TEST_CHECK(canonicalFirst == canonicalSecond);
  TEST_CHECK(canonicalFirst.find("requirement modern.high_resolution 2") != std::string::npos);

  constexpr std::string_view Override = R"PKG(format ct-authored-content-v1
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
  ContentPackage overridePackage;
  TEST_OK(CT::ContentIO::ParsePackageText(Override, "override.ctpkg", overridePackage));
  CT::Content::PackageCatalog catalog;
  TEST_OK(catalog.Add(basePackage));
  TEST_OK(catalog.Add(overridePackage));
  CT::Content::ContentProfile profile;
  profile.name = "override_profile";
  profile.packages = {basePackage.id, overridePackage.id};
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(CT::Content::ResolveContent(catalog, profile, resolved));
  ContentID title;
  TEST_OK(ContentID::Parse(TextTitleID, title));
  const auto* text = std::get_if<CT::Content::PresentationTextDefinition>(resolved->Find(title));
  TEST_CHECK(text != nullptr);
  TEST_CHECK(text != nullptr && text->defaultText == "Override Stage");
  TEST_CHECK(resolved->Find(title) != nullptr);
  return true;
}

bool TestSessionEvaluationAndDeterminism()
{
  ProviderDeclaration declaration = FullDeclaration();
  HeadlessRecordingProvider provider(declaration, 64);
  std::shared_ptr<const ResolvedContent> resolved;
  std::unique_ptr<PresentationSession> session;
  TEST_OK(CreatePresentationSession(provider, PresentationOptions{"en", {}}, resolved, session));
  TEST_CHECK(session->Negotiation().accepted);
  TEST_CHECK(session->ProviderName() == "fixture_full");
  TEST_CHECK(session->Locale() == "en");
  TEST_CHECK(session->FallbackEntries().empty());

  PresentationObservation observation = DemoObservation();
  PresentationFrame frameZero;
  TEST_OK(session->Evaluate(observation, 0, frameZero));
  TEST_CHECK(frameZero.sceneEpoch == 1u);
  TEST_CHECK(frameZero.transition.kind == "fade");
  TEST_CHECK(frameZero.transition.progressPermille == 0);
  TEST_CHECK(frameZero.displayList.size() == 16u);
  for (std::size_t index = 1; index < frameZero.displayList.size(); ++index)
  {
    const DisplayItem& first = frameZero.displayList[index - 1u];
    const DisplayItem& second = frameZero.displayList[index];
    TEST_CHECK(std::tie(first.order, first.kind, first.source, first.resource, first.state) <=
               std::tie(second.order, second.kind, second.source, second.resource, second.state));
  }
  const auto findItem = [](const PresentationFrame& frame, std::string_view source) -> const DisplayItem*
  {
    for (const DisplayItem& item : frame.displayList)
      if (item.source == source)
        return &item;
    return nullptr;
  };
  const DisplayItem* sky = findItem(frameZero, "sky");
  TEST_CHECK(sky != nullptr && sky->position.x == 0 && sky->position.y == 0);
  const DisplayItem* hills = findItem(frameZero, "far_hills");
  TEST_CHECK(hills != nullptr && hills->position.x == -80 && hills->position.y == -5);
  TEST_CHECK(hills != nullptr && hills->effect == "palette_cycle" && hills->effectParam1 == 1);
  const DisplayItem* aura = findItem(frameZero, "aura");
  TEST_CHECK(aura != nullptr && aura->clipped && aura->blend == "add" && aura->effect == "particles");
  const DisplayItem* leader = findItem(frameZero, "leader");
  TEST_CHECK(leader != nullptr && leader->position.x == -96 && leader->position.y == 6);
  TEST_CHECK(leader != nullptr && leader->animationFrame == 0u);
  TEST_CHECK(leader != nullptr && leader->resource == "presentation.slice:presentation.visual/hero");
  TEST_CHECK(leader != nullptr && leader->state == "facing=east;steps=4");
  const DisplayItem* beacon = findItem(frameZero, "beacon");
  TEST_CHECK(beacon != nullptr && beacon->state == "solid" && beacon->position.x == 64 && beacon->position.y == 22);
  TEST_CHECK(frameZero.ui.focus == "menu");
  TEST_CHECK(frameZero.ui.selected == "menu");
  TEST_CHECK(frameZero.ui.focusable.size() == 2u);

  PresentationFrame frameFour;
  TEST_OK(session->Evaluate(observation, 4, frameFour));
  TEST_CHECK(frameFour.transition.progressPermille == 1000);
  TEST_CHECK(frameFour.sceneEpoch == 1u);
  const DisplayItem* leaderFour = findItem(frameFour, "leader");
  TEST_CHECK(leaderFour != nullptr && leaderFour->animationFrame == 1u);
  TEST_CHECK(leaderFour != nullptr && leaderFour->resource == "presentation.slice:presentation.visual/hero_alt");
  TEST_CHECK(frameFour.audio.activeMusic == "presentation.slice:presentation.audio/theme");
  TEST_CHECK(frameFour.audio.musicGain == 220);
  TEST_CHECK(frameFour.audio.activeSfx == "presentation.slice:presentation.audio/chime");
  TEST_CHECK(frameFour.timeline.size() == 7u);
  TEST_CHECK(frameFour.timeline[0].tick == 0u && frameFour.timeline[0].applied);
  TEST_CHECK(!frameFour.timeline[2].applied);
  for (std::size_t index = 1; index < frameFour.timeline.size(); ++index)
    TEST_CHECK(frameFour.timeline[index - 1u].tick <= frameFour.timeline[index].tick);

  PresentationFrame frameTwelve;
  TEST_OK(session->Evaluate(observation, 12, frameTwelve));
  TEST_CHECK(frameTwelve.audio.activeMusic == "presentation.slice:presentation.audio/theme");
  TEST_CHECK(frameTwelve.audio.musicGain == 120);
  TEST_CHECK(frameTwelve.audio.activeSfx == "presentation.slice:presentation.audio/chime");
  PresentationFrame frameEighteen;
  TEST_OK(session->Evaluate(observation, 18, frameEighteen));
  TEST_CHECK(frameEighteen.audio.activeMusic.empty());
  TEST_CHECK(frameEighteen.audio.activeSfx == "presentation.slice:presentation.audio/rumble");
  TEST_CHECK(frameEighteen.audio.musicGain == 120);

  PresentationObservation updated = observation;
  updated.entities[0].position = {48, 32};
  updated.entities[1].state = "open";
  PresentationFrame moved;
  TEST_OK(session->Evaluate(updated, 4, moved));
  const DisplayItem* movedLeader = findItem(moved, "leader");
  TEST_CHECK(movedLeader != nullptr && movedLeader->position.x == -80);
  const DisplayItem* openBeacon = findItem(moved, "beacon");
  TEST_CHECK(openBeacon != nullptr && openBeacon->state == "open");

  HeadlessRecordingProvider freshProvider(declaration, 64);
  std::unique_ptr<PresentationSession> freshSession;
  TEST_OK(CreatePresentationSession(freshProvider, PresentationOptions{"en", {}}, resolved, freshSession));
  PresentationFrame freshFrame;
  TEST_OK(freshSession->Evaluate(updated, 4, freshFrame));
  HeadlessRecordingProvider repeatProvider(declaration, 64);
  std::unique_ptr<PresentationSession> repeatSession;
  TEST_OK(CreatePresentationSession(repeatProvider, PresentationOptions{"en", {}}, resolved, repeatSession));
  PresentationFrame repeated;
  TEST_OK(repeatSession->Evaluate(updated, 4, repeated));
  TEST_CHECK(CT::Presentation::FrameText(freshFrame) == CT::Presentation::FrameText(repeated));
  TEST_CHECK(CT::Presentation::FrameFingerprint(freshFrame) == CT::Presentation::FrameFingerprint(repeated));
  TEST_CHECK(moved.signals.empty());
  TEST_CHECK(CT::Presentation::FrameText(moved).find("signal ") == std::string::npos);
  TEST_CHECK(provider.Frames().size() == 5u);
  return true;
}

bool TestLocaleFontFallbackAndDiagnostics()
{
  ProviderDeclaration declaration = FullDeclaration();
  HeadlessRecordingProvider provider(declaration, 64);
  std::shared_ptr<const ResolvedContent> resolved;
  std::unique_ptr<PresentationSession> sessionFr;
  TEST_OK(CreatePresentationSession(provider, PresentationOptions{"fr", {}}, resolved, sessionFr));
  PresentationObservation observation = DemoObservation();
  PresentationFrame frameFr;
  TEST_OK(sessionFr->Evaluate(observation, 0, frameFr));
  bool foundTitle = false;
  bool foundDialogue = false;
  for (const auto& text : frameFr.texts)
  {
    if (text.key == "show_title")
    {
      foundTitle = true;
      TEST_CHECK(text.locale == "fr");
      TEST_CHECK(text.text == "Scène Étoilée");
      TEST_CHECK(text.family == "menu");
      TEST_CHECK(!text.fallbackUsed);
      TEST_CHECK(text.fontFallbackUsed);
      TEST_CHECK(text.font.Canonical() == "presentation.slice:presentation.font/display_fallback");
    }
    if (text.key == "guide_line")
    {
      foundDialogue = true;
      TEST_CHECK(text.family == "dialogue");
      TEST_CHECK(text.text == "Bienvenue, voyageur.");
      TEST_CHECK(!text.fontFallbackUsed);
    }
    if (text.key == "help_line")
      TEST_CHECK(text.family == "help");
  }
  TEST_CHECK(foundTitle && foundDialogue);

  HeadlessRecordingProvider providerDe(declaration, 64);
  std::unique_ptr<PresentationSession> sessionDe;
  TEST_OK(CreatePresentationSession(providerDe, PresentationOptions{"de", {}}, resolved, sessionDe));
  PresentationFrame frameDe;
  TEST_OK(sessionDe->Evaluate(observation, 0, frameDe));
  for (const auto& text : frameDe.texts)
  {
    TEST_CHECK(text.locale == "en");
    TEST_CHECK(text.fallbackUsed);
    TEST_CHECK(text.text == "Starlight Stage" || text.text == "Welcome, traveler." ||
               text.text == "Use left and right to browse.");
  }

  TemporaryDirectory glyphDir("ct_m7_presentation", "glyph_missing");
  CopyTree(CampaignRoot(), glyphDir.path);
  std::string text = ReadText(glyphDir.path / "presentation_slice.ctpkg");
  WriteText(glyphDir.path / "presentation_slice.ctpkg",
            ReplaceOnce(text, "default_text \"Starlight Stage\"", "default_text \"Starlight Star\""));
  std::string edited = ReadText(glyphDir.path / "presentation_slice.ctpkg");
  edited = ReplaceOnce(edited, "default_text \"Starlight Star\"", "default_text \"Starlight \xE2\x98\x85\"");
  WriteText(glyphDir.path / "presentation_slice.ctpkg", edited);
  std::shared_ptr<const ResolvedContent> glyphResolved;
  TEST_OK(LoadResolved(glyphDir.path, glyphResolved));
  HeadlessRecordingProvider glyphProvider(declaration, 16);
  ContentID show;
  TEST_OK(ContentID::Parse(ShowID, show));
  std::unique_ptr<PresentationSession> glyphSession;
  TEST_OK(PresentationSession::Create(glyphResolved, show, glyphProvider, PresentationOptions{"en", {}}, glyphSession));
  PresentationFrame glyphFrame;
  TEST_ERROR(glyphSession->Evaluate(observation, 0, glyphFrame), ErrorCategory::Validation,
             "presentation.glyph_unavailable");

  TemporaryDirectory localeDir("ct_m7_presentation", "locale_missing");
  CopyTree(CampaignRoot(), localeDir.path);
  std::string localeText = ReadText(localeDir.path / "presentation_slice.ctpkg");
  localeText = RemoveAllLines(std::move(localeText), "  entry fr ");
  std::string withoutTextFallback = RemoveAllLines(localeText, "  fallback_locale en\n");
  const std::string withShowFallback =
    ReplaceOnce(withoutTextFallback, "  default_locale en\n  requirement modern.multi_locale 1",
                "  default_locale en\n  fallback_locale fr\n  requirement modern.multi_locale 1");
  WriteText(localeDir.path / "presentation_slice.ctpkg", withShowFallback);
  std::shared_ptr<const ResolvedContent> localeResolved;
  TEST_OK(LoadResolved(localeDir.path, localeResolved));
  HeadlessRecordingProvider localeProvider(declaration, 16);
  std::unique_ptr<PresentationSession> localeSession;
  TEST_OK(
    PresentationSession::Create(localeResolved, show, localeProvider, PresentationOptions{"de", {}}, localeSession));
  PresentationFrame localeFrame;
  TEST_ERROR(localeSession->Evaluate(observation, 0, localeFrame), ErrorCategory::Validation,
             "presentation.locale_unavailable");
  return true;
}

bool TestProvidersLimitsIsolationAndStaleRejection()
{
  ProviderDeclaration full = FullDeclaration();
  ProviderDeclaration fallback = FallbackDeclaration();
  ProviderDeclaration minimal = MinimalDeclaration();
  ProviderDeclaration old = VersionMismatchDeclaration();
  std::shared_ptr<const ResolvedContent> resolved;

  {
    HeadlessRecordingProvider providerMin(minimal, 8);
    std::unique_ptr<PresentationSession> session;
    TEST_ERROR(CreatePresentationSession(providerMin, PresentationOptions{"en", {}}, resolved, session),
               ErrorCategory::Unsupported, "presentation.capability_unsupported");
  }
  {
    HeadlessRecordingProvider providerOld(old, 8);
    std::unique_ptr<PresentationSession> session;
    TEST_ERROR(CreatePresentationSession(providerOld, PresentationOptions{"en", {}}, resolved, session),
               ErrorCategory::Unsupported, "presentation.capability_version_unsupported");
  }
  HeadlessRecordingProvider fullProvider(full, 8);
  HeadlessRecordingProvider fallbackProvider(fallback, 8);
  std::unique_ptr<PresentationSession> fullSession;
  std::unique_ptr<PresentationSession> fallbackSession;
  TEST_OK(CreatePresentationSession(fullProvider, PresentationOptions{"en", {}}, resolved, fullSession));
  TEST_OK(CreatePresentationSession(fallbackProvider, PresentationOptions{"en", {}}, resolved, fallbackSession));
  TEST_CHECK(fullSession->Negotiation().accepted);
  TEST_CHECK(fallbackSession->Negotiation().accepted);
  TEST_CHECK(!fallbackSession->FallbackEntries().empty());
  TEST_CHECK(fullSession->FallbackEntries().empty());
  const PresentationObservation observation = DemoObservation();
  PresentationFrame fullFrame;
  PresentationFrame fallbackFrame;
  TEST_OK(fullSession->Evaluate(observation, 4, fullFrame));
  TEST_OK(fallbackSession->Evaluate(observation, 4, fallbackFrame));
  TEST_CHECK(CT::Presentation::FrameFingerprint(fullFrame) == CT::Presentation::FrameFingerprint(fallbackFrame));
  TEST_CHECK(CT::Presentation::FrameText(fullFrame) == CT::Presentation::FrameText(fallbackFrame));
  TEST_CHECK(fullProvider.Digest() == fallbackProvider.Digest());
  TEST_CHECK(fullSession->EvaluationCount() == 1u);
  TEST_CHECK(fallbackSession->EvaluationCount() == 1u);

  {
    HeadlessRecordingProvider limitedProvider(full, 8);
    PresentationOptions options;
    options.locale = "en";
    options.limits.maxDisplayItems = 3;
    std::unique_ptr<PresentationSession> session;
    TEST_OK(CreatePresentationSession(limitedProvider, options, resolved, session));
    PresentationFrame frame;
    TEST_ERROR(session->Evaluate(observation, 0, frame), ErrorCategory::ResourceExhausted,
               "presentation.limit_exceeded");
  }
  {
    HeadlessRecordingProvider tinyProvider(full, 1);
    std::unique_ptr<PresentationSession> session;
    TEST_OK(CreatePresentationSession(tinyProvider, PresentationOptions{"en", {}}, resolved, session));
    PresentationFrame first;
    PresentationFrame second;
    TEST_OK(session->Evaluate(observation, 0, first));
    TEST_ERROR(session->Evaluate(observation, 1, second), ErrorCategory::ResourceExhausted,
               "presentation.limit_exceeded");
  }
  {
    ProviderDeclaration duplicate = full;
    duplicate.capabilities.push_back(duplicate.capabilities.front());
    HeadlessRecordingProvider badProvider(duplicate, 8);
    std::unique_ptr<PresentationSession> session;
    TEST_ERROR(CreatePresentationSession(badProvider, PresentationOptions{"en", {}}, resolved, session),
               ErrorCategory::Validation, "presentation.invalid_provider");
  }
  {
    PresentationObservation invalidFocus = observation;
    invalidFocus.focusedElement = "missing";
    PresentationFrame frame;
    TEST_ERROR(fullSession->Evaluate(invalidFocus, 5, frame), ErrorCategory::Validation, "presentation.unknown_focus");
    invalidFocus.focusedElement = "panel";
    TEST_ERROR(fullSession->Evaluate(invalidFocus, 5, frame), ErrorCategory::Validation, "presentation.invalid_focus");
    PresentationObservation tooMany = observation;
    for (int index = 0; index < 300; ++index)
      tooMany.entities.push_back(
        PresentationEntityObservation{"extra" + std::to_string(index), "actor", {0, 0}, "", true});
    PresentationOptions options;
    options.locale = "en";
    options.limits.maxObservationEntities = 8;
    HeadlessRecordingProvider limitProvider(full, 8);
    std::unique_ptr<PresentationSession> limitedSession;
    TEST_OK(CreatePresentationSession(limitProvider, options, resolved, limitedSession));
    TEST_ERROR(limitedSession->Evaluate(tooMany, 0, frame), ErrorCategory::ResourceExhausted,
               "presentation.limit_exceeded");
  }

  PresentationFrame campFrame;
  TEST_OK(fullSession->Evaluate(observation, 6, campFrame));
  PresentationObservation shrine = DemoObservation("shrine");
  PresentationFrame shrineFrame;
  TEST_OK(fullSession->Evaluate(shrine, 7, shrineFrame));
  TEST_CHECK(shrineFrame.sceneEpoch == 2u);
  TEST_CHECK(fullSession->SceneHistory().size() == 1u);
  TEST_CHECK(fullSession->SceneHistory().front().sceneKey == "camp");
  TEST_CHECK(fullSession->SceneHistory().front().epoch == 1u);
  TEST_CHECK(fullProvider.RetiredScenes().size() == 1u);
  TEST_ERROR(fullProvider.Present(campFrame), ErrorCategory::Refused, "presentation.stale_scene");
  PresentationFrame shrineAgain;
  TEST_OK(fullSession->Evaluate(shrine, 8, shrineAgain));
  TEST_CHECK(shrineAgain.sceneEpoch == 2u);
  TEST_OK(fullSession->Retire());
  TEST_CHECK(fullSession->Retired());
  TEST_CHECK(fullSession->SceneHistory().size() == 2u);
  TEST_CHECK(fullProvider.RetiredScenes().size() == 2u);
  PresentationFrame refused;
  TEST_ERROR(fullSession->Evaluate(shrine, 9, refused), ErrorCategory::Refused, "presentation.session_retired");
  TEST_OK(fullSession->Retire());

  PresentationFrame otherFrame;
  TEST_OK(fallbackSession->Evaluate(observation, 9, otherFrame));
  TEST_CHECK(fallbackSession->SceneHistory().empty());
  TEST_CHECK(fallbackSession->EvaluationCount() == 2u);
  TEST_CHECK(!fallbackSession->Retired());
  return true;
}

bool TestCampaignIntegrationScriptInvarianceAndEdits()
{
  ProviderDeclaration full = FullDeclaration();
  ProviderDeclaration fallback = FallbackDeclaration();
  HeadlessRecordingProvider providerOff(full, 64);
  HeadlessRecordingProvider providerOn(full, 64);
  HeadlessRecordingProvider providerFallback(fallback, 64);
  HeadlessRecordingProvider providerUngranted(full, 64);
  std::unique_ptr<CampaignSession> sessionOff;
  std::unique_ptr<CampaignSession> sessionOn;
  std::unique_ptr<CampaignSession> sessionFallback;
  std::unique_ptr<CampaignSession> sessionUngranted;
  TEST_OK(CreateCampaign(CampaignRoot(), providerOff, false, "en", sessionOff));
  TEST_OK(CreateCampaign(CampaignRoot(), providerOn, true, "en", sessionOn));
  TEST_OK(CreateCampaign(CampaignRoot(), providerFallback, false, "en", sessionFallback));
  TEST_OK(CreateCampaign(CampaignRoot(), providerUngranted, false, "en", sessionUngranted, false));
  TEST_CHECK(sessionOff->PresentationSession() != nullptr);
  TEST_CHECK(sessionOff->LastPresentationFrame().has_value());
  TEST_OK(RunDemo(*sessionOff));
  TEST_OK(RunDemo(*sessionOn));
  TEST_OK(RunDemo(*sessionFallback));
  TEST_OK(RunDemo(*sessionUngranted));
  TEST_OK(sessionOff->SubmitInput("finish_show"));
  TEST_OK(sessionOn->SubmitInput("finish_show"));
  TEST_OK(sessionFallback->SubmitInput("finish_show"));
  TEST_OK(sessionUngranted->SubmitInput("finish_show"));
  TEST_CHECK(sessionOff->SemanticFingerprint() == sessionOn->SemanticFingerprint());
  TEST_CHECK(sessionOff->Simulation().StateFingerprint() == sessionOn->Simulation().StateFingerprint());
  TEST_CHECK(sessionOff->SemanticFingerprint() == sessionFallback->SemanticFingerprint());
  TEST_CHECK(sessionOff->Simulation().StateFingerprint() == sessionFallback->Simulation().StateFingerprint());
  TEST_CHECK(sessionOff->LastPresentationFrame().has_value());
  TEST_CHECK(sessionOn->LastPresentationFrame().has_value());
  TEST_CHECK(sessionFallback->LastPresentationFrame().has_value());
  TEST_CHECK(CT::Presentation::FrameFingerprint(*sessionOff->LastPresentationFrame()) ==
             CT::Presentation::FrameFingerprint(*sessionOn->LastPresentationFrame()));
  TEST_CHECK(CT::Presentation::FrameFingerprint(*sessionOff->LastPresentationFrame()) ==
             CT::Presentation::FrameFingerprint(*sessionFallback->LastPresentationFrame()));
  TEST_CHECK(providerOff.Digest() == providerOn.Digest());
  TEST_CHECK(providerOff.Digest() == providerFallback.Digest());
  TEST_CHECK(sessionOff->PresentationSession()->SceneHistory().size() == 2u);
  TEST_CHECK(sessionOff->PresentationSession()->SceneHistory()[0].sceneKey == "camp");
  TEST_CHECK(sessionOff->PresentationSession()->SceneHistory()[1].sceneKey == "shrine");
  TEST_CHECK(sessionOff->LastPresentationFrame()->ui.focus == "help");
  TEST_CHECK(sessionOff->LastPresentationFrame()->signals.empty());
  bool sawRecordedSignals = false;
  for (const PresentationFrame& frame : providerOff.Frames())
    if (!frame.signals.empty())
      sawRecordedSignals = true;
  TEST_CHECK(sawRecordedSignals);
  TEST_CHECK(sessionOff->LastPresentationFrame()->audio.activeMusic == "presentation.slice:presentation.audio/theme");
  const std::vector<CT::Scripting::EventContextInfo> grantedContexts = sessionOff->EventContexts();
  TEST_CHECK(grantedContexts.size() == 1u);
  TEST_CHECK(grantedContexts.front().state == CT::Scripting::ContextState::Completed);
  const std::vector<CT::Scripting::EventContextInfo> deniedContexts = sessionUngranted->EventContexts();
  TEST_CHECK(deniedContexts.size() == 1u);
  TEST_CHECK(deniedContexts.front().state == CT::Scripting::ContextState::Failed);
  TEST_CHECK(deniedContexts.front().diagnosticCode == "capability.denied");
  TEST_CHECK(sessionUngranted->LastPresentationFrame()->ui.focus == "menu");
  TEST_CHECK(sessionUngranted->LastPresentationFrame()->signals.empty());

  TemporaryDirectory oldAPI("ct_m7_presentation", "old_api");
  CopyTree(CampaignRoot(), oldAPI.path);
  std::string apiText = ReadText(oldAPI.path / "presentation_slice.ctpkg");
  WriteText(oldAPI.path / "presentation_slice.ctpkg", ReplaceOnce(apiText, "host_api 3", "host_api 2"));
  HeadlessRecordingProvider providerAPI(full, 8);
  std::unique_ptr<CampaignSession> sessionAPI;
  TEST_ERROR(CreateCampaign(oldAPI.path, providerAPI, false, "en", sessionAPI), ErrorCategory::Validation,
             "script.invalid_content");

  TemporaryDirectory edited("ct_m7_presentation", "authored_edit");
  CopyTree(CampaignRoot(), edited.path);
  std::string editedText = ReadText(edited.path / "presentation_slice.ctpkg");
  editedText = ReplaceOnce(editedText, "default_text \"Starlight Stage\"", "default_text \"Midnight Stage\"");
  editedText = ReplaceOnce(editedText, "entry 0 play_music presentation.slice:presentation.audio/theme 220 0 true",
                           "entry 0 play_music presentation.slice:presentation.audio/theme 140 0 true");
  WriteText(edited.path / "presentation_slice.ctpkg", editedText);
  HeadlessRecordingProvider providerEdited(full, 64);
  std::unique_ptr<CampaignSession> sessionEdited;
  TEST_OK(CreateCampaign(edited.path, providerEdited, false, "en", sessionEdited));
  TEST_OK(RunDemo(*sessionEdited));
  TEST_OK(sessionEdited->SubmitInput("finish_show"));
  TEST_CHECK(sessionEdited->LastPresentationFrame().has_value());
  TEST_CHECK(sessionEdited->LastPresentationFrame()->audio.musicGain == 140);
  bool foundEditedTitle = false;
  for (const auto& text : sessionEdited->LastPresentationFrame()->texts)
    if (text.key == "show_title")
    {
      foundEditedTitle = true;
      TEST_CHECK(text.text == "Midnight Stage");
    }
  TEST_CHECK(foundEditedTitle);
  TEST_CHECK(CT::Presentation::FrameFingerprint(*sessionEdited->LastPresentationFrame()) !=
             CT::Presentation::FrameFingerprint(*sessionOff->LastPresentationFrame()));
  TEST_CHECK(sessionEdited->Outcome() == sessionOff->Outcome());
  TEST_CHECK(sessionEdited->CurrentStage() == sessionOff->CurrentStage());
  TEST_CHECK(sessionEdited->Counters().size() == sessionOff->Counters().size());
  TEST_CHECK(sessionEdited->Counters().front().value == sessionOff->Counters().front().value);
  TEST_CHECK(sessionEdited->TransitionCount() == sessionOff->TransitionCount());

  HeadlessRecordingProvider providerRepeat(full, 64);
  std::unique_ptr<CampaignSession> sessionRepeat;
  TEST_OK(CreateCampaign(CampaignRoot(), providerRepeat, false, "en", sessionRepeat));
  TEST_OK(RunDemo(*sessionRepeat));
  TEST_OK(sessionRepeat->SubmitInput("finish_show"));
  TEST_CHECK(providerRepeat.Digest() == providerOff.Digest());
  TEST_CHECK(sessionRepeat->SemanticFingerprint() == sessionOff->SemanticFingerprint());
  TEST_CHECK(CT::Presentation::FrameFingerprint(*sessionRepeat->LastPresentationFrame()) ==
             CT::Presentation::FrameFingerprint(*sessionOff->LastPresentationFrame()));
  return true;
}

} // namespace

int main()
{
  if (!TestCapabilityCatalogAndNegotiation())
    return 1;
  if (!TestContentValidationReferencesAndMalformed())
    return 1;
  if (!TestCompositionAndCanonicalSerialization())
    return 1;
  if (!TestSessionEvaluationAndDeterminism())
    return 1;
  if (!TestLocaleFontFallbackAndDiagnostics())
    return 1;
  if (!TestProvidersLimitsIsolationAndStaleRejection())
    return 1;
  if (!TestCampaignIntegrationScriptInvarianceAndEdits())
    return 1;
  std::cout << "m7-presentation: all checks passed\n";
  return 0;
}
