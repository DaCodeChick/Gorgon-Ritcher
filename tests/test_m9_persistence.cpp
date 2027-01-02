#include "test_file_support.hpp"
#include "test_m3_common.hpp"

#include <ct/battle/battle_session.hpp>
#include <ct/campaign/campaign_session.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>
#include <ct/persistence/campaign_persistence.hpp>
#include <ct/persistence/compatibility.hpp>
#include <ct/persistence/save_document.hpp>
#include <ct/persistence/storage.hpp>
#include <ct/presentation/presentation.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <algorithm>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <unistd.h>
#include <utility>
#include <vector>

using TestSupport::CopyTree;
using TestSupport::ReadText;
using TestSupport::ReplaceOnce;
using TestSupport::TemporaryDirectory;
using TestSupport::WriteText;

namespace
{

using CT::Battle::BattleCampaignState;
using CT::Battle::BattleLifecycle;
using CT::Battle::BattleOptions;
using CT::Battle::BattleOutcome;
using CT::Battle::BattleSession;
using CT::Campaign::CampaignLifecycle;
using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignPersistentState;
using CT::Campaign::CampaignSession;
using CT::Content::ContentID;
using CT::Content::ContentNamespace;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::FieldDirection;
using CT::Content::PackageCatalog;
using CT::Content::PackageID;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Field::FieldActorID;
using CT::Field::FieldObjectID;
using CT::Field::FieldPlaceID;
using CT::Persistence::CampaignLoadOptions;
using CT::Persistence::CompatibilityDisposition;
using CT::Persistence::CompatibilityReport;
using CT::Persistence::NamespaceField;
using CT::Persistence::NamespaceSection;
using CT::Persistence::NamespaceSectionState;
using CT::Persistence::PublicationDisposition;
using CT::Persistence::PublicationResult;
using CT::Persistence::PublicationSyncOutcome;
using CT::Persistence::RecoveryReport;
using CT::Persistence::SaveDocument;
using CT::Persistence::SaveLimits;
using CT::Persistence::SlotInspection;
using CT::Persistence::StorageFault;
using CT::Persistence::StorageOptions;
using CT::Presentation::HeadlessRecordingProvider;
using CT::Scripting::CapabilityGrant;
using CT::Scripting::ContextID;
using CT::Scripting::ContextState;

constexpr std::string_view CTRoot = CT_M9_CT_ROOT;
constexpr std::string_view CivicRoot = CT_M9_CIVIC_ROOT;
constexpr std::string_view FieldRoot = CT_M9_FIELD_ROOT;
constexpr std::string_view PresentationRoot = CT_M9_PRESENTATION_ROOT;
constexpr std::string_view CTCampaign = "battle.ct:campaign.definition/skirmish";
constexpr std::string_view CivicCampaign = "battle.civic:campaign.definition/council";
constexpr std::string_view FieldCampaign = "field.slice:campaign.definition/expedition";
constexpr std::string_view PresentationCampaign = "presentation.slice:campaign.definition/night_show";
constexpr std::string_view CTProvider = "battle.ct:battle.profile/ct_compat";
constexpr std::string_view CTEncounter = "battle.ct:battle.encounter/skirmish";
constexpr std::string_view CTScript = "battle.ct:script.definition/rules";
constexpr std::string_view CivicProvider = "battle.civic:battle.profile/civic_round";
constexpr std::string_view CivicEncounter = "battle.civic:battle.encounter/council";
constexpr std::string_view CivicScript = "battle.civic:script.definition/rules";

Status ParseID(std::string_view text, ContentID& out)
{
  return ContentID::Parse(text, out);
}

bool IsSynchronizedPublication(const PublicationResult& publication, std::uint64_t generation)
{
  return publication.status.IsOk() && publication.disposition == PublicationDisposition::CommittedSynchronized &&
         publication.boundaryCrossed && publication.generation == generation &&
         publication.synchronization == PublicationSyncOutcome::Complete &&
         publication.retryMayPublishAnotherGeneration && !publication.recoveryRecommended;
}

bool IsFailedBeforeCommit(const PublicationResult& publication, ErrorCategory category, std::string_view code,
                          bool previousRecoverable)
{
  return !publication.status.IsOk() && !publication.status.Diagnostics().empty() &&
         publication.status.Diagnostics().front().category == category &&
         publication.status.Diagnostics().front().code == code &&
         publication.disposition == PublicationDisposition::NotCommitted && !publication.boundaryCrossed &&
         publication.generation == 0u && publication.synchronization == PublicationSyncOutcome::NotAttempted &&
         publication.previousRecoverable == previousRecoverable && !publication.retryMayPublishAnotherGeneration;
}

bool IsFailedAfterCommit(const PublicationResult& publication, std::string_view code, std::uint64_t generation,
                         bool previousRecoverable)
{
  return !publication.status.IsOk() && !publication.status.Diagnostics().empty() &&
         publication.status.Diagnostics().front().code == code &&
         publication.disposition == PublicationDisposition::CommittedSynchronizationFailed &&
         publication.boundaryCrossed && publication.generation == generation &&
         publication.synchronization == PublicationSyncOutcome::Failed &&
         publication.previousRecoverable == previousRecoverable && publication.recoveryRecommended &&
         publication.retryMayPublishAnotherGeneration;
}

bool IsUnsupportedPublication(const PublicationResult& publication, std::uint64_t generation, bool previousRecoverable)
{
  return publication.status.IsOk() &&
         publication.disposition == PublicationDisposition::CommittedSynchronizationUnsupported &&
         publication.boundaryCrossed && publication.generation == generation &&
         publication.synchronization == PublicationSyncOutcome::Unsupported &&
         publication.previousRecoverable == previousRecoverable && !publication.recoveryRecommended &&
         publication.retryMayPublishAnotherGeneration;
}

bool SectionFieldInteger(const SaveDocument& document, std::size_t sectionIndex, std::size_t fieldIndex,
                         std::int64_t expected)
{
  if (sectionIndex >= document.sections.size() || fieldIndex >= document.sections[sectionIndex].fields.size())
    return false;
  const std::int64_t* value = std::get_if<std::int64_t>(&document.sections[sectionIndex].fields[fieldIndex].value);
  return value != nullptr && *value == expected;
}

const NamespaceField* FindSectionField(const NamespaceSection& section, std::string_view name)
{
  for (const NamespaceField& field : section.fields)
    if (field.name == name)
      return &field;
  return nullptr;
}

const NamespaceSection* FindSection(const std::vector<NamespaceSection>& sections, std::string_view nameSpace)
{
  for (const NamespaceSection& section : sections)
    if (section.nameSpace.Value() == nameSpace)
      return &section;
  return nullptr;
}

std::string ReplaceAll(std::string text, std::string_view from, std::string_view to)
{
  if (from.empty())
    return {};
  std::size_t position = 0;
  while ((position = text.find(from, position)) != std::string::npos)
  {
    text.replace(position, from.size(), to);
    position += to.size();
  }
  return text;
}

bool IsIntegerField(const NamespaceSection& section, std::string_view name, std::int64_t expected)
{
  const NamespaceField* field = FindSectionField(section, name);
  if (field == nullptr)
    return false;
  const std::int64_t* value = std::get_if<std::int64_t>(&field->value);
  return value != nullptr && *value == expected;
}

bool IsBoolField(const NamespaceSection& section, std::string_view name, bool expected)
{
  const NamespaceField* field = FindSectionField(section, name);
  if (field == nullptr)
    return false;
  const bool* value = std::get_if<bool>(&field->value);
  return value != nullptr && *value == expected;
}

bool IsTextField(const NamespaceSection& section, std::string_view name, std::string_view expected)
{
  const NamespaceField* field = FindSectionField(section, name);
  if (field == nullptr)
    return false;
  const std::string* value = std::get_if<std::string>(&field->value);
  return value != nullptr && *value == expected;
}

bool IsReferenceField(const NamespaceSection& section, std::string_view name, std::string_view expected)
{
  const NamespaceField* field = FindSectionField(section, name);
  if (field == nullptr)
    return false;
  const ContentID* value = std::get_if<ContentID>(&field->value);
  return value != nullptr && value->Canonical() == expected;
}

struct Fixture final
{
  CT::ContentIO::AuthoredContentSet set{};
  std::shared_ptr<const ResolvedContent> resolved{};
  ContentID campaign{};
};

Status LoadFixture(const std::filesystem::path& root, std::string_view campaignText, Fixture& out)
{
  CT::ContentIO::AuthoredContentSet set;
  if (Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set); !status)
    return status;
  ContentID campaign;
  if (Status status = ParseID(campaignText, campaign); !status)
    return status;
  std::shared_ptr<const ResolvedContent> resolved;
  if (Status status = CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaign, resolved); !status)
    return status;
  out.set = std::move(set);
  out.resolved = std::move(resolved);
  out.campaign = campaign;
  return Status::Ok();
}

CT::Presentation::ProviderDeclaration FullProviderDeclaration()
{
  CT::Presentation::ProviderDeclaration declaration;
  declaration.name = "m9_headless";
  for (const auto& descriptor : CT::Presentation::BuiltinCapabilities())
    declaration.capabilities.push_back(
      CT::Presentation::ProviderCapability{descriptor.token, descriptor.token == "modern.high_resolution" ? 2u : 1u});
  declaration.capabilities.push_back(CT::Presentation::ProviderCapability{"studio.parallax_boost", 1});
  return declaration;
}

void AddGrant(CampaignOptions& options, std::string_view scriptText, std::vector<std::string> capabilities)
{
  CapabilityGrant grant;
  (void)ParseID(scriptText, grant.script);
  grant.capabilities = std::move(capabilities);
  options.scriptGrants.push_back(std::move(grant));
}

CampaignOptions MakeOptions(const Fixture& fixture)
{
  CampaignOptions options;
  options.scriptSources = fixture.set.scriptSources;
  return options;
}

CampaignOptions BattleOptionsFor(const Fixture& fixture, std::string_view scriptText)
{
  CampaignOptions options = MakeOptions(fixture);
  AddGrant(options, scriptText, {"rules.hook"});
  return options;
}

BattleOptions MakeBattleOptions(const Fixture& fixture, std::string_view scriptText, std::uint64_t seed)
{
  BattleOptions options;
  options.seed = seed;
  options.scriptSources = fixture.set.scriptSources;
  CapabilityGrant grant;
  (void)ParseID(scriptText, grant.script);
  grant.capabilities = {"rules.hook"};
  options.scriptGrants.push_back(std::move(grant));
  return options;
}

CampaignOptions FieldOptions(const Fixture& fixture)
{
  CampaignOptions options = MakeOptions(fixture);
  AddGrant(options, "field.slice:script.definition/guide_talk",
           {"field.read", "state.read", "state.write", "actor.inspect", "time.read", "wait.request"});
  AddGrant(options, "field.slice:script.definition/barrier_toggle",
           {"field.read", "field.write", "state.write", "actor.inspect"});
  AddGrant(options, "field.slice:script.definition/crate_toggle", {"field.read", "field.write"});
  AddGrant(options, "field.slice:script.definition/keeper_talk",
           {"field.read", "state.write", "time.read", "wait.request"});
  AddGrant(options, "field.slice:script.definition/bell_ring",
           {"field.read", "state.write", "time.read", "wait.request"});
  return options;
}

CampaignOptions PresentationOptionsFor(const Fixture& fixture, HeadlessRecordingProvider& provider)
{
  CampaignOptions options = MakeOptions(fixture);
  AddGrant(options, "presentation.slice:script.definition/presenter", {"presentation.emit", "time.read"});
  options.presentationProvider = &provider;
  options.presentationLocale = "en";
  return options;
}

Status CreateCampaign(const Fixture& fixture, std::uint64_t seed, CampaignOptions options,
                      std::unique_ptr<CampaignSession>& out)
{
  return CampaignSession::Create(fixture.resolved, fixture.campaign, seed, out, std::move(options));
}

Status MakeNamespaceSection(const Fixture& fixture, std::string_view ownerPackage, std::string_view nameSpace,
                            std::vector<NamespaceField> fields, NamespaceSection& out)
{
  PackageID package;
  if (Status status = CT::Content::ParsePackageID(ownerPackage, package); !status)
    return status;
  ContentNamespace namespaceValue;
  if (Status status = CT::Content::ParseContentNamespace(nameSpace, namespaceValue); !status)
    return status;
  return CT::Persistence::CreateNamespaceSection(*fixture.resolved, fixture.set.catalog, package, namespaceValue,
                                                 std::move(fields), out);
}

std::string SerializeOrDie(const SaveDocument& document, const SaveLimits& limits = {})
{
  std::string text;
  const Status status = CT::Persistence::SerializeSaveDocument(document, text, limits);
  (void)status;
  return text;
}

std::string Rehash(std::string body)
{
  const std::size_t integrity = body.rfind("integrity ");
  if (integrity != std::string::npos)
    body.erase(integrity);
  body += "integrity \"" + CT::Core::HexU64(CT::Core::FNV1a64(body)) + "\"\n";
  return body;
}

bool DriveBattle(BattleSession& session, std::size_t maxTicks)
{
  for (std::size_t step = 0; step < maxTicks && session.Lifecycle() == BattleLifecycle::Active; ++step)
  {
    const auto participants = session.Participants();
    for (const auto& participant : participants)
    {
      if (!participant.alive || participant.controller != CT::Content::BattleController::Manual ||
          participant.actionPending)
        continue;
      for (const auto& action : participant.actions)
        if (session.SubmitAction(participant.handle, action))
          break;
    }
    if (auto status = session.AdvanceTick(); !status.IsOk())
      return false;
  }
  return session.Lifecycle() == BattleLifecycle::Completed;
}

Status ApplyCompletedBattle(CampaignSession& campaign, const Fixture& fixture, std::string_view providerText,
                            std::string_view encounterText, std::string_view scriptText, std::uint64_t seed,
                            BattleOutcome* outcomeOut = nullptr)
{
  ContentID provider;
  ContentID encounter;
  if (Status status = ParseID(providerText, provider); !status)
    return status;
  if (Status status = ParseID(encounterText, encounter); !status)
    return status;
  BattleOptions options = MakeBattleOptions(fixture, scriptText, seed);
  std::unique_ptr<BattleSession> battle;
  if (Status status = BattleSession::Create(fixture.resolved, provider, encounter, std::move(options), battle); !status)
    return status;
  if (!DriveBattle(*battle, 2000))
    return Status::Error(ErrorCategory::InternalDefect, "test.battle_incomplete", "Battle did not complete");
  if (!battle->Outcome().has_value())
    return Status::Error(ErrorCategory::InternalDefect, "test.battle_incomplete", "Battle has no outcome");
  CT::Battle::FieldBattleHandover handover;
  if (Status status = campaign.BeginBattleHandover(provider, encounter, seed, handover); !status)
    return status;
  if (Status status = campaign.FinishBattleHandover(*battle->Outcome()); !status)
    return status;
  if (outcomeOut != nullptr)
    *outcomeOut = *battle->Outcome();
  return Status::Ok();
}

bool ReadCounter(const CampaignSession& session, std::string_view idText, std::int64_t& out)
{
  ContentID id;
  if (!ParseID(idText, id))
    return false;
  return session.Counter(id, out).IsOk();
}

bool ReadFlag(const CampaignSession& session, std::string_view idText, bool& out)
{
  ContentID id;
  if (!ParseID(idText, id))
    return false;
  return session.Flag(id, out).IsOk();
}

std::string CutFromMarker(std::string text, std::string_view marker)
{
  const std::size_t position = text.find(marker);
  if (position == std::string::npos)
    return {};
  return text.substr(0, position);
}

std::string ReplaceBlock(std::string text, std::string_view marker, std::string_view replacement)
{
  const std::size_t start = text.find(marker);
  if (start == std::string::npos)
    return {};
  const std::size_t endMarker = text.find("\nend\n", start + marker.size());
  if (endMarker == std::string::npos)
    return {};
  const std::size_t end = endMarker + 5u;
  text.replace(start, end - start, replacement);
  return text;
}

std::string RemoveBlock(std::string text, std::string_view marker)
{
  return ReplaceBlock(std::move(text), marker, "");
}

bool TestSaveRoundTripAndEligibility()
{
  Fixture fixture;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, fixture));
  TEST_CHECK(fixture.resolved->ProfileName() == "battle_ct_slice");
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(fixture, 42, BattleOptionsFor(fixture, CTScript), session));
  SaveDocument initial;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {}, initial));
  TEST_CHECK(initial.envelope.profileName == "battle_ct_slice");
  TEST_CHECK(initial.envelope.profileVersion == 1u);
  TEST_CHECK(initial.envelope.saveSchemaVersion == CT::Persistence::SaveSchemaVersion);
  TEST_CHECK(initial.envelope.campaignStateSchemaVersion == CT::Persistence::CampaignStateSchemaVersion);
  TEST_CHECK(initial.envelope.engineVersion == CT::Persistence::PersistenceEngineVersion);
  TEST_CHECK(initial.envelope.packages.size() == 2u);

  std::string firstText;
  std::string secondText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(initial, firstText));
  TEST_OK(CT::Persistence::SerializeSaveDocument(initial, secondText));
  TEST_CHECK(firstText == secondText);
  TEST_CHECK(firstText.starts_with("format ct-save-v1\n"));
  SaveDocument parsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(firstText, parsed));
  TEST_CHECK(parsed == initial);
  TEST_CHECK(!initial.envelope.requiredReferences.empty());
  TEST_OK(CT::Persistence::ValidateSaveDocument(initial));

  NamespaceSection section;
  ContentID trophy;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", trophy));
  TEST_OK(
    MakeNamespaceSection(fixture, "battle_ct_slice", "battle.ct",
                         {NamespaceField{"battles", std::int64_t{3}}, NamespaceField{"cleared", true},
                          NamespaceField{"last_location", std::string("outpost")}, NamespaceField{"trophy", trophy},
                          NamespaceField{"wins", std::int64_t{2}}, NamespaceField{"streak", std::int64_t{1}}},
                         section));
  TEST_CHECK(section.schemaVersion == 3u);
  SaveDocument withSection;
  TEST_OK(
    CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, withSection));
  std::string withSectionText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(withSection, withSectionText));
  SaveDocument reparsedWithSection;
  TEST_OK(CT::Persistence::ParseSaveDocument(withSectionText, reparsedWithSection));
  TEST_CHECK(reparsedWithSection == withSection);
  TEST_CHECK(reparsedWithSection.sections.size() == 1u);

  // Active battle handover refuses persistence; completed outcome state persists and refuses duplicate rewards.
  ContentID provider;
  ContentID encounter;
  TEST_OK(ParseID(CTProvider, provider));
  TEST_OK(ParseID(CTEncounter, encounter));
  CT::Battle::FieldBattleHandover handover;
  TEST_OK(session->BeginBattleHandover(provider, encounter, 7, handover));
  SaveDocument refused;
  TEST_ERROR(CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, refused),
             ErrorCategory::Refused, "campaign.battle_active");
  BattleOutcome outcome;
  // Finish handover with a fresh battle outcome through the owning battle session.
  {
    BattleOptions battleOptions = MakeBattleOptions(fixture, CTScript, 7);
    std::unique_ptr<BattleSession> battle;
    // Handover is active; complete a separate battle to derive the outcome then apply to campaign handover.
    TEST_OK(BattleSession::Create(fixture.resolved, provider, encounter, std::move(battleOptions), battle));
    TEST_CHECK(DriveBattle(*battle, 2000));
    TEST_CHECK(battle->Outcome().has_value());
    outcome = *battle->Outcome();
    TEST_OK(session->FinishBattleHandover(outcome));
  }
  TEST_CHECK(session->BattleCampaignState().appliedOutcomes.size() == 1u);
  TEST_CHECK(session->BattleCampaignState().roster.size() >= 2u);
  const BattleCampaignState beforeState = session->BattleCampaignState();
  SaveDocument afterBattle;
  TEST_OK(
    CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, afterBattle));
  TEST_CHECK(afterBattle.campaign.battle == beforeState);
  std::string afterBattleText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(afterBattle, afterBattleText));
  SaveDocument afterBattleParsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(afterBattleText, afterBattleParsed));
  TEST_CHECK(afterBattleParsed == afterBattle);

  CompatibilityReport report;
  std::unique_ptr<CampaignSession> restored;
  std::vector<NamespaceSection> restoredSections;
  CampaignLoadOptions loadOptions;
  loadOptions.campaignOptions = BattleOptionsFor(fixture, CTScript);
  TEST_OK(CT::Persistence::LoadCampaignSave(afterBattleParsed, fixture.resolved, fixture.set.catalog, restored,
                                            restoredSections, report, loadOptions));
  TEST_CHECK(report.disposition == CompatibilityDisposition::DirectlyCompatible);
  TEST_CHECK(report.loadable);
  TEST_CHECK(restoredSections.size() == 1u);
  TEST_CHECK(restored->BattleCampaignState() == beforeState);
  TEST_CHECK(restored->SemanticFingerprint() == session->SemanticFingerprint());
  TEST_ERROR(restored->ApplyBattleOutcome(outcome), ErrorCategory::Refused, "campaign.battle_outcome_applied");
  TEST_CHECK(restored->BattleCampaignState() == beforeState);

  // Foreign and stale handles never become valid in restored sessions.
  CT::Sim::EntityID originalActor;
  TEST_OK(session->CreateActor(9u, 77, originalActor));
  SaveDocument withActor;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, withActor));
  std::unique_ptr<CampaignSession> actorRestored;
  std::vector<NamespaceSection> actorSections;
  CompatibilityReport actorReport;
  TEST_OK(CT::Persistence::LoadCampaignSave(withActor, fixture.resolved, fixture.set.catalog, actorRestored,
                                            actorSections, actorReport, loadOptions));
  TEST_CHECK(!actorRestored->Entities().IsAlive(originalActor));
  TEST_ERROR(actorRestored->DestroyActor(originalActor), ErrorCategory::Validation, "entity.foreign_handle");
  CT::Sim::EntityID freshActor;
  TEST_OK(actorRestored->CreateActor(9u, 77, freshActor));
  CT::Campaign::CampaignPersistentState stateForStale;
  TEST_OK(actorRestored->CapturePersistentState(stateForStale));
  TEST_OK(actorRestored->RestorePersistentState(stateForStale));
  TEST_CHECK(!actorRestored->Entities().IsAlive(freshActor));
  TEST_ERROR(actorRestored->DestroyActor(freshActor), ErrorCategory::Validation, "entity.stale_handle");
  return true;
}

bool TestFieldAndPresentationBoundaries()
{
  Fixture fieldFixture;
  TEST_OK(LoadFixture(std::filesystem::path(FieldRoot), FieldCampaign, fieldFixture));
  CampaignOptions fieldOptions = FieldOptions(fieldFixture);
  fieldOptions.enableTrace = true;
  std::unique_ptr<CampaignSession> fieldSession;
  TEST_OK(CreateCampaign(fieldFixture, 42, fieldOptions, fieldSession));
  SaveDocument initialField;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*fieldSession, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                               initialField));
  TEST_CHECK(initialField.campaign.hasEventRuntime);

  TEST_OK(fieldSession->PrepareFieldMove(FieldDirection::East));
  SaveDocument pendingField;
  TEST_ERROR(CT::Persistence::CaptureCampaignSave(*fieldSession, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                                  pendingField),
             ErrorCategory::Refused, "campaign.execution_state_unsupported");
  TEST_OK(fieldSession->Advance());

  FieldObjectID crate;
  TEST_OK(FieldObjectID::Parse("crate", crate));
  TEST_OK(fieldSession->FieldInteractObject(crate));
  FieldActorID guide;
  TEST_OK(FieldActorID::Parse("guide", guide));
  TEST_OK(fieldSession->FieldInteractActor(guide));
  const CT::Field::FieldInteractionOutcome interaction = fieldSession->LastFieldInteractionOutcome();
  TEST_CHECK(interaction.accepted);
  const ContextID guideContext = interaction.context;
  TEST_CHECK(fieldSession->EventContext(guideContext).has_value());
  TEST_CHECK(fieldSession->EventContext(guideContext)->state == ContextState::Waiting);
  SaveDocument waitingEvent;
  TEST_ERROR(CT::Persistence::CaptureCampaignSave(*fieldSession, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                                  waitingEvent),
             ErrorCategory::Refused, "campaign.execution_state_unsupported");
  TEST_OK(fieldSession->Advance());
  TEST_ERROR(CT::Persistence::CaptureCampaignSave(*fieldSession, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                                  waitingEvent),
             ErrorCategory::Refused, "campaign.execution_state_unsupported");
  TEST_OK(fieldSession->Advance());
  TEST_CHECK(fieldSession->EventContext(guideContext)->state == ContextState::Completed);
  std::int64_t keys = 0;
  TEST_CHECK(ReadCounter(*fieldSession, "field.slice:campaign.counter/keys", keys));
  bool guideSpoke = false;
  TEST_CHECK(ReadFlag(*fieldSession, "field.slice:campaign.flag/guide_spoke", guideSpoke));
  CT::Sim::EntityID guideEntity;
  TEST_OK(fieldSession->FieldRuntime()->ActorEntity(guide, guideEntity));
  // The interaction completed; capture now succeeds with terminal event history and field state.
  SaveDocument fieldSave;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*fieldSession, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                               fieldSave));
  TEST_CHECK(fieldSave.campaign.hasEventRuntime);
  TEST_CHECK(!fieldSave.campaign.eventRuntime.contexts.empty());
  TEST_CHECK(fieldSave.campaign.field.has_value());
  const std::uint64_t savedFingerprint = fieldSession->SemanticFingerprint();
  std::string fieldText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(fieldSave, fieldText));
  SaveDocument fieldParsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(fieldText, fieldParsed));
  std::unique_ptr<CampaignSession> restoredField;
  std::vector<NamespaceSection> fieldSections;
  CompatibilityReport fieldReport;
  CampaignLoadOptions fieldLoad;
  fieldLoad.campaignOptions = FieldOptions(fieldFixture);
  fieldLoad.campaignOptions.enableTrace = true;
  TEST_OK(CT::Persistence::LoadCampaignSave(fieldParsed, fieldFixture.resolved, fieldFixture.set.catalog, restoredField,
                                            fieldSections, fieldReport, fieldLoad));
  TEST_CHECK(restoredField->SemanticFingerprint() == savedFingerprint);
  TEST_CHECK(restoredField->EventContext(guideContext).has_value());
  TEST_CHECK(restoredField->EventContext(guideContext)->state == ContextState::Completed);
  TEST_CHECK(!restoredField->Entities().IsAlive(guideEntity));
  std::int64_t restoredKeys = 0;
  TEST_CHECK(ReadCounter(*restoredField, "field.slice:campaign.counter/keys", restoredKeys));
  TEST_CHECK(restoredKeys == keys);
  bool restoredGuideSpoke = false;
  TEST_CHECK(ReadFlag(*restoredField, "field.slice:campaign.flag/guide_spoke", restoredGuideSpoke));
  TEST_CHECK(restoredGuideSpoke == guideSpoke);

  // Deterministic post-restore continuation: same commands, equivalent state at each step.
  const std::vector<FieldDirection> directions = {FieldDirection::East, FieldDirection::West, FieldDirection::South,
                                                  FieldDirection::South, FieldDirection::East};
  for (const FieldDirection direction : directions)
  {
    TEST_OK(fieldSession->PrepareFieldMove(direction));
    TEST_OK(fieldSession->Advance());
    TEST_OK(restoredField->PrepareFieldMove(direction));
    TEST_OK(restoredField->Advance());
    TEST_CHECK(fieldSession->SemanticFingerprint() == restoredField->SemanticFingerprint());
    CampaignPersistentState left;
    CampaignPersistentState right;
    TEST_OK(fieldSession->CapturePersistentState(left));
    TEST_OK(restoredField->CapturePersistentState(right));
    TEST_CHECK(left.simulation.rngStreams == right.simulation.rngStreams);
    TEST_CHECK(left.field == right.field);
  }
  TEST_OK(fieldSession->Pause());
  SaveDocument pausedField;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*fieldSession, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                               pausedField));
  TEST_CHECK(pausedField.campaign.lifecycle == CampaignLifecycle::Paused);
  std::unique_ptr<CampaignSession> pausedRestored;
  std::vector<NamespaceSection> pausedSections;
  CompatibilityReport pausedReport;
  TEST_OK(CT::Persistence::LoadCampaignSave(pausedField, fieldFixture.resolved, fieldFixture.set.catalog,
                                            pausedRestored, pausedSections, pausedReport, fieldLoad));
  TEST_CHECK(pausedRestored->Lifecycle() == CampaignLifecycle::Paused);
  TEST_ERROR(pausedRestored->Advance(), ErrorCategory::Refused, "campaign.paused");
  TEST_OK(restoredField->Terminate());
  SaveDocument terminated;
  TEST_ERROR(CT::Persistence::CaptureCampaignSave(*restoredField, fieldFixture.resolved, fieldFixture.set.catalog, {},
                                                  terminated),
             ErrorCategory::Refused, "campaign.terminated");

  // Presentation reconstruction uses a fresh headless provider and preserves authoritative state.
  Fixture showFixture;
  TEST_OK(LoadFixture(std::filesystem::path(PresentationRoot), PresentationCampaign, showFixture));
  auto declaration = FullProviderDeclaration();
  HeadlessRecordingProvider provider(declaration, 1024);
  std::unique_ptr<CampaignSession> showSession;
  TEST_OK(CreateCampaign(showFixture, 5, PresentationOptionsFor(showFixture, provider), showSession));
  TEST_CHECK(showSession->PresentationSession() != nullptr);
  ContextID presentationContext = 0;
  TEST_OK(showSession->SubmitEvent("present_scene", std::nullopt, &presentationContext));
  TEST_OK(showSession->Advance());
  TEST_CHECK(showSession->EventContext(presentationContext).has_value());
  TEST_CHECK(showSession->EventContext(presentationContext)->state == ContextState::Completed);
  SaveDocument showSave;
  TEST_OK(
    CT::Persistence::CaptureCampaignSave(*showSession, showFixture.resolved, showFixture.set.catalog, {}, showSave));
  TEST_CHECK(showSave.campaign.presentationShow.has_value());
  TEST_CHECK(showSave.campaign.presentationLocale == "en");
  const std::uint64_t showFingerprint = showSession->SemanticFingerprint();
  HeadlessRecordingProvider restoredProvider(declaration, 1024);
  CampaignLoadOptions showLoad;
  showLoad.campaignOptions = PresentationOptionsFor(showFixture, restoredProvider);
  std::unique_ptr<CampaignSession> restoredShow;
  std::vector<NamespaceSection> showSections;
  CompatibilityReport showReport;
  TEST_OK(CT::Persistence::LoadCampaignSave(showSave, showFixture.resolved, showFixture.set.catalog, restoredShow,
                                            showSections, showReport, showLoad));
  TEST_CHECK(restoredShow->PresentationSession() != nullptr);
  TEST_CHECK(restoredShow->PresentationSession()->Locale() == "en");
  TEST_CHECK(restoredShow->SemanticFingerprint() == showFingerprint);
  TEST_CHECK(restoredShow->LastPresentationFrame().has_value());
  TEST_CHECK(showReport.disposition == CompatibilityDisposition::DirectlyCompatible);
  return true;
}

bool TestStoragePublicationAndRecovery()
{
  Fixture fixture;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, fixture));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(fixture, 42, BattleOptionsFor(fixture, CTScript), session));
  auto makeDoc = [&](std::int64_t battles, SaveDocument& out)
  {
    NamespaceSection section;
    ContentID trophy;
    if (!ParseID("battle.ct:battle.equipment/blade", trophy))
      return false;
    const Status sectionStatus =
      MakeNamespaceSection(fixture, "battle_ct_slice", "battle.ct",
                           {NamespaceField{"battles", battles}, NamespaceField{"cleared", true},
                            NamespaceField{"last_location", std::string("storage")}, NamespaceField{"trophy", trophy},
                            NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                           section);
    if (!sectionStatus.IsOk())
      return false;
    return CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, out).IsOk();
  };
  SaveDocument docA;
  SaveDocument docB;
  SaveDocument docC;
  SaveDocument docD;
  TEST_CHECK(makeDoc(1, docA));
  TEST_CHECK(makeDoc(2, docB));
  TEST_CHECK(makeDoc(3, docC));
  TEST_CHECK(makeDoc(4, docD));

  {
    TemporaryDirectory temp("ct_m9_storage", "basic");
    const std::filesystem::path root = temp.path / "saves";
    const PublicationResult first = CT::Persistence::SaveToSlot(root, fixture.campaign, "one", docA);
    TEST_OK(first.status);
    TEST_CHECK(IsSynchronizedPublication(first, 1u));
    TEST_CHECK(!first.previousRecoverable);
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "one", loaded));
    TEST_CHECK(loaded.campaign == docA.campaign);
    TEST_CHECK(loaded.envelope.generation == 1u);
    const PublicationResult second = CT::Persistence::SaveToSlot(root, fixture.campaign, "one", docB);
    TEST_OK(second.status);
    TEST_CHECK(IsSynchronizedPublication(second, 2u));
    TEST_CHECK(second.previousRecoverable);
    TEST_CHECK(!loaded.envelope.requiredReferences.empty());
    SlotInspection inspection;
    TEST_OK(CT::Persistence::InspectSlot(root, fixture.campaign, "one", inspection));
    TEST_CHECK(inspection.currentValid);
    TEST_CHECK(inspection.hasPrevious && inspection.previousValid);
    TEST_CHECK(inspection.generation == 2u);
    TEST_CHECK(inspection.profileVersion == 1u);
    TEST_CHECK(inspection.sizeBytes > 0u);
    TEST_CHECK(inspection.artifacts.size() >= 2u);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "two", directory));
    const PublicationResult otherSlot = CT::Persistence::SaveToSlot(root, fixture.campaign, "two", docC);
    TEST_OK(otherSlot.status);
    TEST_CHECK(IsSynchronizedPublication(otherSlot, 1u));
    SaveDocument oneLoaded;
    SaveDocument twoLoaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "one", oneLoaded));
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "two", twoLoaded));
    TEST_CHECK(SectionFieldInteger(oneLoaded, 0u, 0u, 2));
    TEST_CHECK(SectionFieldInteger(twoLoaded, 0u, 0u, 3));
  }

  struct FaultCase final
  {
    StorageFault fault;
    std::string_view expectedCode;
    bool published{false};
    bool previousRecoverable{true};
  };
  const std::vector<FaultCase> faults = {
    {StorageFault::CreateStaging, "save.create_failed", false},
    {StorageFault::PartialWrite, "save.write_failed", false},
    {StorageFault::Write, "save.write_failed", false},
    {StorageFault::SyncFile, "save.sync_failed", false},
    {StorageFault::BackupRename, "save.backup_rename_failed", false},
    {StorageFault::PublishRename, "save.publish_failed", false},
    {StorageFault::Cleanup, "save.cleanup_failed", false, false},
    {StorageFault::InvalidStagedData, "save.invalid_staged_data", false},
    {StorageFault::DirectorySync, "save.directory_sync_failed", true},
  };
  for (const FaultCase& faultCase : faults)
  {
    TemporaryDirectory temp("ct_m9_storage_fault", faultCase.expectedCode);
    const std::filesystem::path root = temp.path / "saves";
    const PublicationResult first = CT::Persistence::SaveToSlot(root, fixture.campaign, "fault", docA);
    const PublicationResult second = CT::Persistence::SaveToSlot(root, fixture.campaign, "fault", docB);
    TEST_OK(first.status);
    TEST_OK(second.status);
    TEST_CHECK(IsSynchronizedPublication(second, 2u));
    StorageOptions options;
    options.faults.fault = faultCase.fault;
    const PublicationResult publication = CT::Persistence::SaveToSlot(root, fixture.campaign, "fault", docD, options);
    if (faultCase.published)
      TEST_CHECK(IsFailedAfterCommit(publication, faultCase.expectedCode, 3u, faultCase.previousRecoverable));
    else
      TEST_CHECK(IsFailedBeforeCommit(publication,
                                      faultCase.fault == StorageFault::InvalidStagedData ? ErrorCategory::Validation
                                                                                         : ErrorCategory::Refused,
                                      faultCase.expectedCode, faultCase.previousRecoverable));
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "fault", loaded));
    if (faultCase.published)
    {
      TEST_CHECK(loaded.envelope.generation == 3u);
      TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 4));
      SlotInspection inspection;
      TEST_OK(CT::Persistence::InspectSlot(root, fixture.campaign, "fault", inspection));
      TEST_CHECK(inspection.hasPrevious && inspection.previousValid);
      TEST_CHECK(inspection.generation == 3u);
      bool previousIsGenerationTwo = false;
      for (const CT::Persistence::SlotArtifactInfo& artifact : inspection.artifacts)
        previousIsGenerationTwo =
          previousIsGenerationTwo || (artifact.kind == "previous" && artifact.valid && artifact.generation == 2u);
      TEST_CHECK(previousIsGenerationTwo);
    }
    else
    {
      TEST_CHECK(loaded.envelope.generation == 2u);
      TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 2));
    }
  }

  {
    TemporaryDirectory temp("ct_m9_storage_fault", "unsupported_directory_sync");
    const std::filesystem::path root = temp.path / "saves";
    const PublicationResult first = CT::Persistence::SaveToSlot(root, fixture.campaign, "unsupported", docA);
    const PublicationResult second = CT::Persistence::SaveToSlot(root, fixture.campaign, "unsupported", docB);
    TEST_OK(first.status);
    TEST_OK(second.status);
    StorageOptions options;
    options.faults.fault = StorageFault::DirectorySyncUnsupported;
    const PublicationResult publication =
      CT::Persistence::SaveToSlot(root, fixture.campaign, "unsupported", docD, options);
    TEST_CHECK(IsUnsupportedPublication(publication, 3u, true));
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "unsupported", loaded));
    TEST_CHECK(loaded.envelope.generation == 3u);
    TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 4));
    SlotInspection inspection;
    TEST_OK(CT::Persistence::InspectSlot(root, fixture.campaign, "unsupported", inspection));
    TEST_CHECK(inspection.hasPrevious && inspection.previousValid && inspection.generation == 3u);
  }

  {
    TemporaryDirectory temp("ct_m9_storage_fault", "rollback_rename_failure");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "rollback", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "rollback", docB).status);
    StorageOptions options;
    options.faults.fault = StorageFault::RollbackRename;
    const PublicationResult publication =
      CT::Persistence::SaveToSlot(root, fixture.campaign, "rollback", docD, options);
    TEST_CHECK(IsFailedBeforeCommit(publication, ErrorCategory::Refused, "save.publish_failed", true));
    TEST_CHECK(publication.recoveryRecommended);
    TEST_CHECK(!publication.retryMayPublishAnotherGeneration);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "rollback", directory));
    TEST_CHECK(!std::filesystem::exists(directory / "current.save"));
    TEST_CHECK(std::filesystem::exists(directory / "previous.save"));
    SaveDocument missing;
    TEST_ERROR(CT::Persistence::LoadFromSlot(root, fixture.campaign, "rollback", missing), ErrorCategory::Refused,
               "save.missing_save");
    RecoveryReport recovered;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "rollback", recovered));
    TEST_CHECK(recovered.recovered && recovered.action == RecoveryReport::Action::PromotedPrevious);
    TEST_CHECK(recovered.generation == 2u);
    TEST_CHECK(recovered.publication.disposition == PublicationDisposition::CommittedSynchronized);
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "rollback", loaded));
    TEST_CHECK(loaded.envelope.generation == 2u);
    TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 2));
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_promote");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "recover", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "recover", docB).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "recover", directory));
    std::filesystem::remove(directory / "previous.save");
    std::filesystem::rename(directory / "current.save", directory / "previous.save");
    RecoveryReport report;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "recover", report));
    TEST_CHECK(report.recovered);
    TEST_CHECK(report.action == RecoveryReport::Action::PromotedPrevious);
    TEST_CHECK(report.generation == 2u);
    TEST_CHECK(report.publication.boundaryCrossed && report.publication.generation == 2u);
    TEST_CHECK(report.publication.disposition == PublicationDisposition::CommittedSynchronized);
    TEST_CHECK(report.publication.synchronization == PublicationSyncOutcome::Complete);
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "recover", loaded));
    TEST_CHECK(loaded.envelope.generation == 2u);
    TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 2));
    RecoveryReport repeated;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "recover", repeated));
    TEST_CHECK(!repeated.recovered);
    TEST_CHECK(repeated.action == RecoveryReport::Action::None);
    TEST_CHECK(repeated.generation == 2u);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_sync_failure");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "recover_sync", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "recover_sync", docB).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "recover_sync", directory));
    std::filesystem::remove(directory / "previous.save");
    std::filesystem::rename(directory / "current.save", directory / "previous.save");
    StorageOptions options;
    options.faults.fault = StorageFault::DirectorySync;
    RecoveryReport report;
    const Status status = CT::Persistence::RecoverSlot(root, fixture.campaign, "recover_sync", report, options);
    TEST_CHECK(!status.IsOk() && !status.Diagnostics().empty());
    TEST_CHECK(status.Diagnostics().front().code == "save.directory_sync_failed");
    TEST_CHECK(report.recovered && report.action == RecoveryReport::Action::PromotedPrevious);
    TEST_CHECK(report.generation == 2u);
    TEST_CHECK(report.publication.boundaryCrossed && report.publication.generation == 2u);
    TEST_CHECK(report.publication.disposition == PublicationDisposition::CommittedSynchronizationFailed);
    TEST_CHECK(report.publication.synchronization == PublicationSyncOutcome::Failed);
    TEST_CHECK(report.publication.previousRecoverable && report.publication.recoveryRecommended);
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "recover_sync", loaded));
    TEST_CHECK(loaded.envelope.generation == 2u);
    TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 2));
    TEST_CHECK(std::filesystem::exists(directory / "previous.save"));
    RecoveryReport repeated;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "recover_sync", repeated));
    TEST_CHECK(!repeated.recovered && repeated.action == RecoveryReport::Action::None);
    TEST_CHECK(repeated.generation == 2u);
    TEST_CHECK(!repeated.publication.boundaryCrossed);
    const PublicationResult retry = CT::Persistence::SaveToSlot(root, fixture.campaign, "recover_sync", docC);
    TEST_OK(retry.status);
    TEST_CHECK(IsSynchronizedPublication(retry, 3u));
    TEST_CHECK(retry.retryMayPublishAnotherGeneration);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_sync_unsupported");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "recover_unsupported", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "recover_unsupported", docB).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "recover_unsupported", directory));
    std::filesystem::remove(directory / "previous.save");
    std::filesystem::rename(directory / "current.save", directory / "previous.save");
    StorageOptions options;
    options.faults.fault = StorageFault::DirectorySyncUnsupported;
    RecoveryReport report;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "recover_unsupported", report, options));
    TEST_CHECK(report.recovered && report.action == RecoveryReport::Action::PromotedPrevious);
    TEST_CHECK(report.publication.boundaryCrossed && report.publication.generation == 2u);
    TEST_CHECK(report.publication.disposition == PublicationDisposition::CommittedSynchronizationUnsupported);
    TEST_CHECK(report.publication.synchronization == PublicationSyncOutcome::Unsupported);
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "recover_unsupported", loaded));
    TEST_CHECK(loaded.envelope.generation == 2u);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "campaign_facade_publication");
    const std::filesystem::path root = temp.path / "saves";
    NamespaceSection section;
    ContentID blade;
    TEST_OK(ParseID("battle.ct:battle.equipment/blade", blade));
    TEST_OK(
      MakeNamespaceSection(fixture, "battle_ct_slice", "battle.ct",
                           {NamespaceField{"battles", std::int64_t{1}}, NamespaceField{"cleared", true},
                            NamespaceField{"last_location", std::string("facade")}, NamespaceField{"trophy", blade},
                            NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                           section));
    const PublicationResult first =
      CT::Persistence::SaveCampaignToSlot(root, "facade", *session, fixture.resolved, fixture.set.catalog, {section});
    TEST_OK(first.status);
    TEST_CHECK(IsSynchronizedPublication(first, 1u));
    StorageOptions options;
    options.faults.fault = StorageFault::DirectorySync;
    const PublicationResult postCommit = CT::Persistence::SaveCampaignToSlot(root, "facade", *session, fixture.resolved,
                                                                             fixture.set.catalog, {section}, options);
    TEST_CHECK(IsFailedAfterCommit(postCommit, "save.directory_sync_failed", 2u, true));
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "facade", loaded));
    TEST_CHECK(loaded.envelope.generation == 2u);
    TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 1));
    TEST_OK(session->Terminate());
    const PublicationResult captureFailure = CT::Persistence::SaveCampaignToSlot(
      root, "capture_failure", *session, fixture.resolved, fixture.set.catalog, {section});
    TEST_CHECK(!captureFailure.status.IsOk() && !captureFailure.status.Diagnostics().empty());
    TEST_CHECK(captureFailure.status.Diagnostics().front().code == "campaign.terminated");
    TEST_CHECK(captureFailure.disposition == PublicationDisposition::NotCommitted);
    TEST_CHECK(!captureFailure.boundaryCrossed && captureFailure.generation == 0u &&
               captureFailure.synchronization == PublicationSyncOutcome::NotAttempted &&
               !captureFailure.retryMayPublishAnotherGeneration);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_cleanup");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "clean", docA).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "clean", directory));
    WriteText(directory / ".stage-stale.tmp", "garbage");
    RecoveryReport report;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "clean", report));
    TEST_CHECK(report.recovered);
    TEST_CHECK(report.action == RecoveryReport::Action::CleanedStaging);
    TEST_CHECK(!std::filesystem::exists(directory / ".stage-stale.tmp"));
    RecoveryReport repeated;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "clean", repeated));
    TEST_CHECK(!repeated.recovered);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_stage_only");
    const std::filesystem::path root = temp.path / "saves";
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "staged", directory));
    std::filesystem::create_directories(directory);
    SaveDocument stagedDocument = docA;
    stagedDocument.envelope.generation = 1u;
    std::string validText;
    TEST_OK(CT::Persistence::SerializeSaveDocument(stagedDocument, validText));
    WriteText(directory / ".stage-valid.tmp", validText);
    RecoveryReport report;
    TEST_ERROR(CT::Persistence::RecoverSlot(root, fixture.campaign, "staged", report), ErrorCategory::Refused,
               "save.uncommitted_staging_only");
    TEST_CHECK(std::filesystem::exists(directory / ".stage-valid.tmp"));
    TEST_CHECK(!std::filesystem::exists(directory / "current.save"));
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_corrupt_current");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "corrupt", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "corrupt", docB).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "corrupt", directory));
    WriteText(directory / "current.save", "not a save");
    RecoveryReport report;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "corrupt", report));
    TEST_CHECK(report.action == RecoveryReport::Action::PromotedPrevious);
    TEST_CHECK(report.generation == 1u);
    SaveDocument loaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "corrupt", loaded));
    TEST_CHECK(loaded.envelope.generation == 1u);
    TEST_CHECK(SectionFieldInteger(loaded, 0u, 0u, 1));
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_ambiguous");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "ambiguous", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "ambiguous", docB).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "ambiguous", docC).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "ambiguous", directory));
    std::filesystem::rename(directory / "current.save", directory / "swap.tmp");
    std::filesystem::rename(directory / "previous.save", directory / "current.save");
    std::filesystem::rename(directory / "swap.tmp", directory / "previous.save");
    RecoveryReport report;
    TEST_ERROR(CT::Persistence::RecoverSlot(root, fixture.campaign, "ambiguous", report), ErrorCategory::Refused,
               "save.recovery_ambiguous");
    TEST_CHECK(report.generation == 0u);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_cleanup_fault");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "cleanfault", docA).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "cleanfault", directory));
    WriteText(directory / ".stage-left.tmp", "garbage");
    StorageOptions options;
    options.faults.fault = StorageFault::Cleanup;
    RecoveryReport report;
    TEST_ERROR(CT::Persistence::RecoverSlot(root, fixture.campaign, "cleanfault", report, options),
               ErrorCategory::Refused, "save.cleanup_failed");
    TEST_CHECK(!report.cleanupComplete);
    TEST_CHECK(std::filesystem::exists(directory / ".stage-left.tmp"));
    RecoveryReport retry;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "cleanfault", retry));
    TEST_CHECK(retry.cleanupComplete);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_promote_fault");
    const std::filesystem::path root = temp.path / "saves";
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "promotefault", docA).status);
    TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "promotefault", docB).status);
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "promotefault", directory));
    std::filesystem::remove(directory / "previous.save");
    std::filesystem::rename(directory / "current.save", directory / "previous.save");
    StorageOptions options;
    options.faults.fault = StorageFault::PublishRename;
    RecoveryReport report;
    TEST_ERROR(CT::Persistence::RecoverSlot(root, fixture.campaign, "promotefault", report, options),
               ErrorCategory::Refused, "save.publish_failed");
    TEST_CHECK(!std::filesystem::exists(directory / "current.save"));
    TEST_CHECK(std::filesystem::exists(directory / "previous.save"));
    RecoveryReport retry;
    TEST_OK(CT::Persistence::RecoverSlot(root, fixture.campaign, "promotefault", retry));
    TEST_CHECK(retry.recovered);
    TEST_CHECK(retry.generation == 2u);
  }

  {
    TemporaryDirectory temp("ct_m9_storage", "recovery_none");
    const std::filesystem::path root = temp.path / "saves";
    std::filesystem::path directory = temp.path / "slot";
    TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "none", directory));
    std::filesystem::create_directories(directory);
    WriteText(directory / "current.save", "corrupt");
    RecoveryReport report;
    TEST_ERROR(CT::Persistence::RecoverSlot(root, fixture.campaign, "none", report), ErrorCategory::Refused,
               "save.no_valid_save");
    TEST_CHECK(ReadText(directory / "current.save") == "corrupt");
  }
  return true;
}

bool TestSlotIsolationAndSecurity()
{
  TEST_ERROR(CT::Persistence::ValidateSlotToken(""), ErrorCategory::Validation, "save.invalid_slot");
  TEST_ERROR(CT::Persistence::ValidateSlotToken("../escape"), ErrorCategory::Validation, "save.invalid_slot");
  TEST_ERROR(CT::Persistence::ValidateSlotToken("Upper"), ErrorCategory::Validation, "save.invalid_slot");
  TEST_ERROR(CT::Persistence::ValidateSlotToken("a/b"), ErrorCategory::Validation, "save.invalid_slot");
  TEST_ERROR(CT::Persistence::ValidateSlotToken(std::string(49u, 'a')), ErrorCategory::Validation, "save.invalid_slot");

  Fixture ctFixture;
  Fixture civicFixture;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, ctFixture));
  TEST_OK(LoadFixture(std::filesystem::path(CivicRoot), CivicCampaign, civicFixture));
  std::unique_ptr<CampaignSession> ctSession;
  std::unique_ptr<CampaignSession> civicSession;
  TEST_OK(CreateCampaign(ctFixture, 42, BattleOptionsFor(ctFixture, CTScript), ctSession));
  TEST_OK(CreateCampaign(civicFixture, 43, BattleOptionsFor(civicFixture, CivicScript), civicSession));
  SaveDocument ctDoc;
  SaveDocument civicDoc;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*ctSession, ctFixture.resolved, ctFixture.set.catalog, {}, ctDoc));
  TEST_OK(
    CT::Persistence::CaptureCampaignSave(*civicSession, civicFixture.resolved, civicFixture.set.catalog, {}, civicDoc));
  std::filesystem::path ctPath;
  std::filesystem::path civicPath;
  TEST_OK(CT::Persistence::BuildSlotDirectory("root", ctFixture.campaign, "shared", ctPath));
  TEST_OK(CT::Persistence::BuildSlotDirectory("root", civicFixture.campaign, "shared", civicPath));
  TEST_CHECK(ctPath != civicPath);
  TEST_ERROR(CT::Persistence::BuildSlotDirectory("root", ContentID{}, "shared", ctPath), ErrorCategory::Validation,
             "save.invalid_campaign");

  TemporaryDirectory temp("ct_m9_isolation", "campaigns");
  const std::filesystem::path root = temp.path / "saves";
  TEST_OK(CT::Persistence::SaveToSlot(root, ctFixture.campaign, "shared", ctDoc).status);
  TEST_OK(CT::Persistence::SaveToSlot(root, civicFixture.campaign, "shared", civicDoc).status);
  SaveDocument ctLoaded;
  SaveDocument civicLoaded;
  TEST_OK(CT::Persistence::LoadFromSlot(root, ctFixture.campaign, "shared", ctLoaded));
  TEST_OK(CT::Persistence::LoadFromSlot(root, civicFixture.campaign, "shared", civicLoaded));
  TEST_CHECK(ctLoaded.envelope.campaignID == ctFixture.campaign);
  TEST_CHECK(civicLoaded.envelope.campaignID == civicFixture.campaign);
  ContentID otherCampaign;
  TEST_OK(ParseID("battle.ct:campaign.definition/other", otherCampaign));
  SaveDocument missing;
  TEST_ERROR(CT::Persistence::LoadFromSlot(root, otherCampaign, "shared", missing), ErrorCategory::Refused,
             "save.missing_slot");

  // Slot isolation: distinct slots do not overwrite each other, and migration of one does not touch another.
  TEST_OK(CT::Persistence::SaveToSlot(root, ctFixture.campaign, "slot_one", ctDoc).status);
  TEST_OK(CT::Persistence::SaveToSlot(root, ctFixture.campaign, "slot_two", ctDoc).status);
  // Slot two deliberately belongs to the same campaign directory with a forged document; save refuses mismatch.
  TEST_CHECK(IsFailedBeforeCommit(CT::Persistence::SaveToSlot(root, ctFixture.campaign, "slot_three", civicDoc),
                                  ErrorCategory::Validation, "save.campaign_mismatch", false));
  std::filesystem::path slotOnePath;
  TEST_OK(CT::Persistence::BuildSlotDirectory(root, ctFixture.campaign, "slot_one", slotOnePath));
  const std::string slotOneBefore = ReadText(slotOnePath / "current.save");
  SaveDocument slotTwoLoaded;
  TEST_OK(CT::Persistence::LoadFromSlot(root, ctFixture.campaign, "slot_two", slotTwoLoaded));
  TEST_CHECK(ReadText(slotOnePath / "current.save") == slotOneBefore);

  // Malformed campaign path input cannot escape. Copying another campaign's save into a slot is refused.
  std::filesystem::path civicSlotPath;
  TEST_OK(CT::Persistence::BuildSlotDirectory(root, civicFixture.campaign, "shared", civicSlotPath));
  WriteText(civicSlotPath / "current.save", ReadText(slotOnePath / "current.save"));
  TEST_ERROR(CT::Persistence::LoadFromSlot(root, civicFixture.campaign, "shared", missing), ErrorCategory::Validation,
             "save.campaign_mismatch");
  TEST_CHECK(IsFailedBeforeCommit(CT::Persistence::SaveToSlot(root, ctFixture.campaign, "../escape", ctDoc),
                                  ErrorCategory::Validation, "save.invalid_slot", false));

  // Symlink slot directory and symlink artifacts are refused without following targets.
  TemporaryDirectory symlinkTemp("ct_m9_isolation", "symlink");
  const std::filesystem::path symlinkRoot = symlinkTemp.path / "saves";
  TEST_OK(CT::Persistence::SaveToSlot(symlinkRoot, ctFixture.campaign, "link", ctDoc).status);
  std::filesystem::path linkDirectory;
  TEST_OK(CT::Persistence::BuildSlotDirectory(symlinkRoot, ctFixture.campaign, "link", linkDirectory));
  const std::filesystem::path movedDirectory = symlinkTemp.path / "moved";
  std::filesystem::rename(linkDirectory, movedDirectory);
  std::filesystem::create_symlink(movedDirectory, linkDirectory);
  TEST_CHECK(IsFailedBeforeCommit(CT::Persistence::SaveToSlot(symlinkRoot, ctFixture.campaign, "link", ctDoc),
                                  ErrorCategory::Validation, "save.symlink_refused", false));
  TEST_ERROR(CT::Persistence::LoadFromSlot(symlinkRoot, ctFixture.campaign, "link", missing), ErrorCategory::Validation,
             "save.symlink_refused");
  std::filesystem::remove(linkDirectory);
  std::filesystem::rename(movedDirectory, linkDirectory);
  const std::filesystem::path victim = symlinkTemp.path / "victim.txt";
  WriteText(victim, "victim");
  std::filesystem::remove(linkDirectory / "current.save");
  std::filesystem::create_symlink(victim, linkDirectory / "current.save");
  TEST_ERROR(CT::Persistence::LoadFromSlot(symlinkRoot, ctFixture.campaign, "link", missing), ErrorCategory::Validation,
             "save.symlink_refused");
  TEST_CHECK(IsFailedBeforeCommit(CT::Persistence::SaveToSlot(symlinkRoot, ctFixture.campaign, "link", ctDoc),
                                  ErrorCategory::Validation, "save.symlink_refused", false));
  RecoveryReport symlinkReport;
  TEST_ERROR(CT::Persistence::RecoverSlot(symlinkRoot, ctFixture.campaign, "link", symlinkReport),
             ErrorCategory::Validation, "save.symlink_refused");
  TEST_CHECK(ReadText(victim) == "victim");

  // Exclusive slot lock detects another writer.
  TemporaryDirectory lockTemp("ct_m9_isolation", "lock");
  const std::filesystem::path lockRoot = lockTemp.path / "saves";
  TEST_OK(CT::Persistence::SaveToSlot(lockRoot, ctFixture.campaign, "locked", ctDoc).status);
  std::filesystem::path lockDirectory;
  TEST_OK(CT::Persistence::BuildSlotDirectory(lockRoot, ctFixture.campaign, "locked", lockDirectory));
  const int lockFd = ::open((lockDirectory / ".lock").c_str(), O_RDWR | O_CLOEXEC);
  TEST_CHECK(lockFd >= 0);
  TEST_CHECK(::flock(lockFd, LOCK_EX | LOCK_NB) == 0);
  TEST_CHECK(IsFailedBeforeCommit(CT::Persistence::SaveToSlot(lockRoot, ctFixture.campaign, "locked", ctDoc),
                                  ErrorCategory::Refused, "save.slot_locked", false));
  (void)::flock(lockFd, LOCK_UN);
  (void)::close(lockFd);
  TEST_OK(CT::Persistence::SaveToSlot(lockRoot, ctFixture.campaign, "locked", ctDoc).status);
  return true;
}

bool TestDefensiveParsingAndNegativeValidation()
{
  Fixture fixture;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, fixture));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(fixture, 42, BattleOptionsFor(fixture, CTScript), session));
  NamespaceSection section;
  ContentID trophy;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", trophy));
  TEST_OK(
    MakeNamespaceSection(fixture, "battle_ct_slice", "battle.ct",
                         {NamespaceField{"battles", std::int64_t{1}}, NamespaceField{"cleared", true},
                          NamespaceField{"last_location", std::string("outpost")}, NamespaceField{"trophy", trophy},
                          NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                         section));
  SaveDocument document;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, document));
  const std::string valid = SerializeOrDie(document);
  SaveDocument parsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(valid, parsed));
  TEST_CHECK(parsed == document);

  TEST_ERROR(CT::Persistence::ParseSaveDocument("", parsed), ErrorCategory::MalformedInput, "save.malformed");
  {
    std::string unsupported = valid;
    const std::size_t position = unsupported.find("format ct-save-v1");
    unsupported.replace(position, 16u, "format ct-save-v2");
    TEST_ERROR(CT::Persistence::ParseSaveDocument(Rehash(unsupported), parsed), ErrorCategory::Unsupported,
               "save.unsupported_version");
  }
  {
    std::string mismatched = valid;
    const std::size_t position = mismatched.find("campaign_record");
    mismatched.insert(position, "generation 0\n");
    TEST_ERROR(CT::Persistence::ParseSaveDocument(Rehash(mismatched), parsed), ErrorCategory::MalformedInput,
               "save.duplicate_field");
  }
  {
    std::string unknown = valid;
    const std::size_t position = unknown.find("campaign_record");
    unknown.insert(position, "mystery_tag 1\n");
    TEST_ERROR(CT::Persistence::ParseSaveDocument(Rehash(unknown), parsed), ErrorCategory::MalformedInput,
               "save.unknown_tag");
  }
  {
    std::string corrupted = valid;
    const std::size_t position = corrupted.find("outpost");
    corrupted[position] = 'O';
    TEST_ERROR(CT::Persistence::ParseSaveDocument(corrupted, parsed), ErrorCategory::MalformedInput,
               "save.integrity_mismatch");
  }
  {
    std::string overflow = valid;
    const std::size_t position = overflow.find("generation 0");
    overflow.replace(position, 12u, "generation 999999999999999999999999999");
    TEST_ERROR(CT::Persistence::ParseSaveDocument(Rehash(overflow), parsed), ErrorCategory::Validation,
               "save.invalid_number");
  }
  {
    std::string encoding = valid;
    encoding.insert(encoding.size() / 2u, 1, static_cast<char>(0xFF));
    TEST_ERROR(CT::Persistence::ParseSaveDocument(encoding, parsed), ErrorCategory::MalformedInput, "save.malformed");
  }
  {
    SaveLimits tiny;
    tiny.maxFileBytes = 32u;
    TEST_ERROR(CT::Persistence::ParseSaveDocument(valid, parsed, tiny), ErrorCategory::ResourceExhausted,
               "save.limit_exceeded");
    SaveLimits smallCollections;
    smallCollections.maxCollectionItems = 1u;
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(document, smallCollections), ErrorCategory::ResourceExhausted,
               "save.limit_exceeded");
    SaveLimits smallString;
    smallString.maxStringBytes = 3u;
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(document, smallString), ErrorCategory::ResourceExhausted,
               "save.limit_exceeded");
  }
  {
    SaveDocument duplicateSections = document;
    duplicateSections.sections.push_back(document.sections.front());
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(duplicateSections), ErrorCategory::Validation,
               "save.duplicate_section");
    SaveLimits sectionLimit;
    sectionLimit.maxSections = 1u;
    NamespaceSection other;
    TEST_OK(MakeNamespaceSection(fixture, "mod_ct", "mod.ct",
                                 {NamespaceField{"charge", std::int64_t{1}}, NamespaceField{"note", std::string("x")},
                                  NamespaceField{"primed", false}},
                                 other));
    duplicateSections.sections = {section, other};
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(duplicateSections, sectionLimit), ErrorCategory::ResourceExhausted,
               "save.limit_exceeded");
  }
  {
    SaveDocument badCampaign = document;
    ContentID wrongFamily;
    TEST_OK(ParseID("battle.ct:campaign.stage/outpost", wrongFamily));
    badCampaign.envelope.campaignID = wrongFamily;
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(badCampaign), ErrorCategory::Validation, "save.invalid_campaign");
    SaveDocument wrongSelected = document;
    ContentID civicID;
    TEST_OK(ParseID("battle.civic:campaign.definition/council", civicID));
    wrongSelected.envelope.campaignID = civicID;
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(wrongSelected), ErrorCategory::Validation,
               "save.campaign_mismatch");
    SaveDocument badSection = document;
    badSection.sections[0].schemaVersion = 0u;
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(badSection), ErrorCategory::Validation, "save.invalid_section");
  }
  {
    NamespaceSection wrong;
    TEST_ERROR(MakeNamespaceSection(fixture, "battle_ct_slice", "mod.ct", {}, wrong), ErrorCategory::Validation,
               "save.namespace_not_owned");
    NamespaceSection badValue;
    TEST_ERROR(
      MakeNamespaceSection(fixture, "battle_ct_slice", "battle.ct",
                           {NamespaceField{"battles", std::int64_t{-1}}, NamespaceField{"cleared", true},
                            NamespaceField{"last_location", std::string("outpost")}, NamespaceField{"trophy", trophy},
                            NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                           badValue),
      ErrorCategory::Validation, "save.invalid_section_payload");
    ContentNamespace namespaceValue;
    TEST_OK(CT::Content::ParseContentNamespace("battle.ct", namespaceValue));
    PackageID owner;
    TEST_OK(CT::Content::ParsePackageID("battle_ct_slice", owner));
    const CT::Content::ContentPackage* package = fixture.set.catalog.Find(owner);
    TEST_CHECK(package != nullptr);
    const CT::Content::PersistenceSchemaDefinition* battleSchema =
      package == nullptr ? nullptr : CT::Persistence::FindSchema(*package, namespaceValue, 3u);
    TEST_CHECK(battleSchema != nullptr);
    NamespaceSection wrongFamilyValue = section;
    ContentID stageID;
    TEST_OK(ParseID("battle.ct:campaign.stage/outpost", stageID));
    for (NamespaceField& field : wrongFamilyValue.fields)
      if (field.name == "trophy")
        field.value = stageID;
    if (battleSchema != nullptr)
      TEST_ERROR(CT::Persistence::ValidateSectionAgainstSchema(wrongFamilyValue, *battleSchema),
                 ErrorCategory::Validation, "save.incompatible_family");
  }
  return true;
}

bool TestCompatibilityAndMigration()
{
  Fixture destination;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, destination));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(destination, 42, BattleOptionsFor(destination, CTScript), session));
  NamespaceSection currentCT;
  NamespaceSection currentMod;
  ContentID blade;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", blade));
  TEST_OK(
    MakeNamespaceSection(destination, "battle_ct_slice", "battle.ct",
                         {NamespaceField{"battles", std::int64_t{2}}, NamespaceField{"cleared", true},
                          NamespaceField{"last_location", std::string("outpost")}, NamespaceField{"trophy", blade},
                          NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                         currentCT));
  TEST_OK(MakeNamespaceSection(destination, "mod_ct", "mod.ct",
                               {NamespaceField{"charge", std::int64_t{4}}, NamespaceField{"note", std::string("camp")},
                                NamespaceField{"primed", false}},
                               currentMod));
  SaveDocument currentDoc;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, destination.resolved, destination.set.catalog,
                                               {currentCT, currentMod}, currentDoc));

  TemporaryDirectory sourceTemp("ct_m9_compat", "source_v1");
  CopyTree(std::filesystem::path(CTRoot), sourceTemp.path);
  {
    const std::filesystem::path mainPath = sourceTemp.path / "battle_ct_slice.ctpkg";
    const std::string v1Main = CutFromMarker(ReadText(mainPath), "persistence_schema battle.ct 2");
    TEST_CHECK(!v1Main.empty());
    WriteText(mainPath, v1Main);
    const std::filesystem::path modPath = sourceTemp.path / "mod_ct.ctpkg";
    const std::string v1Mod = CutFromMarker(ReadText(modPath), "persistence_schema mod.ct 2");
    TEST_CHECK(!v1Mod.empty());
    WriteText(modPath, v1Mod);
  }
  Fixture source;
  TEST_OK(LoadFixture(sourceTemp.path, CTCampaign, source));
  std::unique_ptr<CampaignSession> sourceSession;
  TEST_OK(CreateCampaign(source, 42, BattleOptionsFor(source, CTScript), sourceSession));
  NamespaceSection sourceCT;
  NamespaceSection sourceMod;
  TEST_OK(MakeNamespaceSection(source, "battle_ct_slice", "battle.ct",
                               {NamespaceField{"battles", std::int64_t{7}}, NamespaceField{"cleared", true},
                                NamespaceField{"last_place", std::string("outpost")}, NamespaceField{"trophy", blade}},
                               sourceCT));
  TEST_CHECK(sourceCT.schemaVersion == 1u);
  TEST_OK(MakeNamespaceSection(source, "mod_ct", "mod.ct",
                               {NamespaceField{"charge", std::int64_t{4}}, NamespaceField{"note", std::string("camp")}},
                               sourceMod));
  TEST_CHECK(sourceMod.schemaVersion == 1u);
  SaveDocument sourceDoc;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*sourceSession, source.resolved, source.set.catalog,
                                               {sourceCT, sourceMod}, sourceDoc));
  const SaveDocument sourceSnapshot = sourceDoc;
  CampaignLoadOptions loadOptions;
  loadOptions.campaignOptions = BattleOptionsFor(destination, CTScript);

  // Direct migration chain across three schema versions plus a second namespace migration.
  {
    std::unique_ptr<CampaignSession> migrated;
    std::vector<NamespaceSection> sections;
    CompatibilityReport report;
    TEST_OK(CT::Persistence::LoadCampaignSave(sourceDoc, destination.resolved, destination.set.catalog, migrated,
                                              sections, report, loadOptions));
    TEST_CHECK(report.disposition == CompatibilityDisposition::CompatibleAfterMigration);
    TEST_CHECK(report.migrated && report.loadable);
    TEST_CHECK(report.migrationSteps.size() == 3u);
    const NamespaceSection* ctSection = FindSection(sections, "battle.ct");
    const NamespaceSection* modSection = FindSection(sections, "mod.ct");
    TEST_CHECK(ctSection != nullptr && modSection != nullptr);
    if (ctSection == nullptr || modSection == nullptr)
      return false;
    TEST_CHECK(ctSection->schemaVersion == 3u);
    TEST_CHECK(ctSection->state == NamespaceSectionState::Active);
    TEST_CHECK(IsIntegerField(*ctSection, "wins", 5));
    TEST_CHECK(IsIntegerField(*ctSection, "streak", 0));
    TEST_CHECK(IsTextField(*ctSection, "last_location", "outpost"));
    TEST_CHECK(IsReferenceField(*ctSection, "trophy", "battle.ct:battle.equipment/blade"));
    TEST_CHECK(modSection->schemaVersion == 2u);
    TEST_CHECK(IsBoolField(*modSection, "primed", false));
    TEST_CHECK(migrated->SemanticFingerprint() == sourceSession->SemanticFingerprint());
    TEST_CHECK(sourceDoc == sourceSnapshot);
  }

  // Compatible package version update without schema change is directly compatible.
  {
    TemporaryDirectory updatedTemp("ct_m9_compat", "package_update");
    CopyTree(std::filesystem::path(CTRoot), updatedTemp.path);
    const std::filesystem::path mainPath = updatedTemp.path / "battle_ct_slice.ctpkg";
    std::string text = ReadText(mainPath);
    text = ReplaceOnce(text, "version 1.0.0", "version 1.1.0");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture updated;
    TEST_OK(LoadFixture(updatedTemp.path, CTCampaign, updated));
    SaveDocument candidate;
    CompatibilityReport report;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(currentDoc, *updated.resolved, updated.set.catalog, candidate, report));
    TEST_CHECK(report.disposition == CompatibilityDisposition::DirectlyCompatible);
    bool foundVersion = false;
    for (const auto& package : candidate.envelope.packages)
      if (package.id.Value() == "battle_ct_slice")
        foundVersion = package.version.Canonical() == "1.1.0";
    TEST_CHECK(foundVersion);
  }

  // Incompatible package update: destination declares a newer schema with no migration path.
  {
    TemporaryDirectory temp("ct_m9_compat", "missing_migration");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = ReadText(mainPath);
    text +=
      "\npersistence_schema battle.ct 4\n  field integer battles 0 100000\n  field bool cleared\n"
      "  field text last_location 64\n  field reference trophy battle.equipment\n"
      "  field integer wins 0 50\n  field integer streak 0 100\nend\n";
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(currentDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::MissingMigration);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.missing_migration");
  }

  // Missing intermediate transition.
  {
    TemporaryDirectory temp("ct_m9_compat", "missing_intermediate");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = RemoveBlock(ReadText(mainPath), "persistence_migration battle.ct 2 battle.ct 3\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(sourceDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::MissingMigration);
  }

  // Ambiguous migration definitions.
  {
    TemporaryDirectory temp("ct_m9_compat", "ambiguous");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = ReadText(mainPath);
    text += "\npersistence_migration battle.ct 1 battle.ct 3\n  transform set battles 1\nend\n";
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(sourceDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::AmbiguousMigration);
  }

  // Cyclic migration definitions.
  {
    TemporaryDirectory temp("ct_m9_compat", "cyclic");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = ReplaceBlock(ReadText(mainPath), "persistence_migration battle.ct 2 battle.ct 3\n",
                                    "persistence_migration battle.ct 2 battle.ct 1\n  transform set battles 0\nend\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(sourceDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::CyclicMigration);
  }

  // Unsupported future schema version.
  {
    TemporaryDirectory temp("ct_m9_compat", "future");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = RemoveBlock(ReadText(mainPath), "persistence_schema battle.ct 3\n");
    text = RemoveBlock(text, "persistence_migration battle.ct 2 battle.ct 3\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    WriteText(temp.path / "battle_ct_old.ctpkg",
              "format ct-authored-content-v1\npackage battle_ct_old\nversion 1.0.0\n"
              "contributor battle_ct_team\nnamespace battle.ct\n\n"
              "persistence_schema battle.ct 3\n  field integer battles 0 100000\n  field bool cleared\n"
              "  field text last_location 64\n  field reference trophy battle.equipment\n"
              "  field integer wins 0 50\n  field integer streak 0 100\nend\n");
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(currentDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::IncompatibleVersion);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.future_schema");
  }

  // Migration bounds: chain length and aggregate work.
  {
    SaveLimits chainLimit;
    chainLimit.maxMigrationChainLength = 1u;
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status = CT::Persistence::PrepareSaveForLoad(sourceDoc, *destination.resolved, destination.set.catalog,
                                                              candidate, report, chainLimit);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::MigrationResourceExhausted);
    SaveLimits workLimit;
    workLimit.maxMigrationWork = 2u;
    const Status workStatus = CT::Persistence::PrepareSaveForLoad(
      sourceDoc, *destination.resolved, destination.set.catalog, candidate, report, workLimit);
    TEST_CHECK(!workStatus.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::MigrationResourceExhausted);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.migration_work_limit");
  }

  // Failed migration operation preserves source save and reports the operation failure.
  {
    TemporaryDirectory temp("ct_m9_compat", "failed_op");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text =
      ReplaceOnce(ReadText(mainPath), "transform clamp wins 0 50", "transform add wins 9223372036854775807");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(sourceDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::InvalidSavedState);
    TEST_CHECK(sourceDoc == sourceSnapshot);
  }

  // Invalid post-migration state fails destination validation.
  {
    TemporaryDirectory temp("ct_m9_compat", "invalid_post");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = ReplaceBlock(
      ReadText(mainPath), "persistence_schema battle.ct 3\n",
      "persistence_schema battle.ct 3\n  field integer battles 0 100000\n  field bool cleared\n"
      "  field text last_location 64\n  field reference trophy battle.equipment\n"
      "  field integer wins 0 50\n  field integer streak 0 100\n  field integer required_extra 0 10\nend\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(sourceDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::InvalidSavedState);
  }

  // Source validation failure from an out-of-bounds recorded field.
  {
    SaveDocument mutated = sourceDoc;
    NamespaceSection* ctSection = nullptr;
    for (NamespaceSection& section : mutated.sections)
      if (section.nameSpace.Value() == "battle.ct")
        ctSection = &section;
    TEST_CHECK(ctSection != nullptr);
    if (ctSection == nullptr)
      return false;
    bool modified = false;
    for (NamespaceField& field : ctSection->fields)
      if (field.name == "battles")
      {
        field.value = std::int64_t{-1};
        modified = true;
      }
    TEST_CHECK(modified);
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(mutated, *destination.resolved, destination.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::InvalidSavedState);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.source_validation_failed");
  }

  // Missing required definition.
  {
    SaveDocument mutated = currentDoc;
    ContentID missing;
    TEST_OK(ParseID("battle.ct:battle.equipment/missing", missing));
    bool modified = false;
    for (NamespaceSection& section : mutated.sections)
      if (section.nameSpace.Value() == "battle.ct")
        for (NamespaceField& field : section.fields)
          if (field.name == "trophy")
          {
            field.value = missing;
            modified = true;
          }
    TEST_CHECK(modified);
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(mutated, *destination.resolved, destination.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::MissingRequiredContent);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.missing_definition");
  }

  // Migration remap outside namespace ownership scope is refused.
  {
    TemporaryDirectory temp("ct_m9_compat", "remap_scope");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text =
      ReplaceBlock(ReadText(mainPath), "persistence_migration battle.ct 2 battle.ct 3\n",
                   "persistence_migration battle.ct 2 battle.ct 3\n  rename last_place last_location\n"
                   "  add integer streak 0 0 100\n  transform clamp wins 0 50\n"
                   "  remap trophy battle.ct:battle.equipment/blade other.ns:battle.equipment/x\nend\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(sourceDoc, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::InvalidSavedState);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.migration_scope");
  }

  // Explicit content-reference rename through authored migration remap.
  {
    TemporaryDirectory temp("ct_m9_compat", "rename_reference");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text =
      ReplaceAll(ReadText(mainPath), "battle.ct:battle.equipment/blade", "battle.ct:battle.equipment/armblade");
    text = ReplaceBlock(std::move(text), "persistence_migration battle.ct 2 battle.ct 3\n",
                        "persistence_migration battle.ct 2 battle.ct 3\n  rename last_place last_location\n"
                        "  add integer streak 0 0 100\n  transform clamp wins 0 50\n"
                        "  remap trophy battle.ct:battle.equipment/blade battle.ct:battle.equipment/armblade\nend\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    std::unique_ptr<CampaignSession> migrated;
    std::vector<NamespaceSection> sections;
    CompatibilityReport report;
    CampaignLoadOptions targetOptions;
    targetOptions.campaignOptions = BattleOptionsFor(target, CTScript);
    TEST_OK(CT::Persistence::LoadCampaignSave(sourceDoc, target.resolved, target.set.catalog, migrated, sections,
                                              report, targetOptions));
    TEST_CHECK(report.disposition == CompatibilityDisposition::CompatibleAfterMigration);
    const NamespaceSection* ctSection = FindSection(sections, "battle.ct");
    TEST_CHECK(ctSection != nullptr);
    if (ctSection == nullptr)
      return false;
    TEST_CHECK(IsReferenceField(*ctSection, "trophy", "battle.ct:battle.equipment/armblade"));
  }

  // Migration definition ownership violation is rejected by authored content validation.
  {
    TemporaryDirectory temp("ct_m9_compat", "ownership");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text = ReadText(mainPath);
    text += "\npersistence_migration foreign.ns 1 foreign.ns 2\n  transform set battles 0\nend\n";
    WriteText(mainPath, text);
    Fixture target;
    TEST_ERROR(LoadFixture(temp.path, CTCampaign, target), ErrorCategory::Validation, "content.persistence_ownership");
  }
  return true;
}

bool TestNamespaceLifecycleAndReplacement()
{
  Fixture destination;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, destination));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(destination, 42, BattleOptionsFor(destination, CTScript), session));
  NamespaceSection ctSection;
  NamespaceSection modSection;
  ContentID blade;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", blade));
  TEST_OK(
    MakeNamespaceSection(destination, "battle_ct_slice", "battle.ct",
                         {NamespaceField{"battles", std::int64_t{2}}, NamespaceField{"cleared", true},
                          NamespaceField{"last_location", std::string("outpost")}, NamespaceField{"trophy", blade},
                          NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                         ctSection));
  TEST_OK(MakeNamespaceSection(destination, "mod_ct", "mod.ct",
                               {NamespaceField{"charge", std::int64_t{4}}, NamespaceField{"note", std::string("camp")},
                                NamespaceField{"primed", true}},
                               modSection));
  SaveDocument document;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, destination.resolved, destination.set.catalog,
                                               {ctSection, modSection}, document));

  // Package removal retains section inactive, resave preserves it, reinstall reactivates it.
  TemporaryDirectory removedTemp("ct_m9_lifecycle", "removed");
  CopyTree(std::filesystem::path(CTRoot), removedTemp.path);
  std::filesystem::remove(removedTemp.path / "mod_ct.ctpkg");
  {
    const std::filesystem::path mainPath = removedTemp.path / "battle_ct_slice.ctpkg";
    std::string text = ReplaceOnce(ReadText(mainPath), "  root mod_ct\n", "");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
  }
  Fixture withoutMod;
  TEST_OK(LoadFixture(removedTemp.path, CTCampaign, withoutMod));
  SaveDocument candidate;
  CompatibilityReport report;
  TEST_OK(
    CT::Persistence::PrepareSaveForLoad(document, *withoutMod.resolved, withoutMod.set.catalog, candidate, report));
  TEST_CHECK(report.disposition == CompatibilityDisposition::InactiveStateRetained);
  TEST_CHECK(report.loadable && report.inactiveRetained);
  bool hasMissingPackageDiagnostic = false;
  bool hasInactiveDiagnostic = false;
  for (const CT::Core::Diagnostic& diagnostic : report.diagnostics)
  {
    hasMissingPackageDiagnostic = hasMissingPackageDiagnostic || diagnostic.code == "save.missing_package";
    hasInactiveDiagnostic = hasInactiveDiagnostic || diagnostic.code == "save.inactive_section_retained";
  }
  TEST_CHECK(hasMissingPackageDiagnostic && hasInactiveDiagnostic);
  const NamespaceSection* retained = FindSection(candidate.sections, "mod.ct");
  TEST_CHECK(retained != nullptr && retained->state == NamespaceSectionState::Inactive);
  if (retained == nullptr)
    return false;
  TEST_CHECK(IsIntegerField(*retained, "charge", 4));
  TEST_CHECK(IsTextField(*retained, "note", "camp"));

  CampaignLoadOptions loadOptions;
  loadOptions.campaignOptions = BattleOptionsFor(withoutMod, CTScript);
  std::unique_ptr<CampaignSession> withoutModSession;
  std::vector<NamespaceSection> restoredSections;
  TEST_OK(CT::Persistence::LoadCampaignSave(document, withoutMod.resolved, withoutMod.set.catalog, withoutModSession,
                                            restoredSections, report, loadOptions));
  SaveDocument resaved;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*withoutModSession, withoutMod.resolved, withoutMod.set.catalog,
                                               restoredSections, resaved));
  const NamespaceSection* resavedMod = FindSection(resaved.sections, "mod.ct");
  TEST_CHECK(resavedMod != nullptr && resavedMod->state == NamespaceSectionState::Inactive);
  TEST_CHECK(IsTextField(*resavedMod, "note", "camp"));

  // Reinstall original package: inactive state validates and becomes active without loss.
  std::unique_ptr<CampaignSession> reinstalledSession;
  std::vector<NamespaceSection> reinstalledSections;
  CampaignLoadOptions reinstallOptions;
  reinstallOptions.campaignOptions = BattleOptionsFor(destination, CTScript);
  TEST_OK(CT::Persistence::LoadCampaignSave(resaved, destination.resolved, destination.set.catalog, reinstalledSession,
                                            reinstalledSections, report, reinstallOptions));
  const NamespaceSection* activeMod = FindSection(reinstalledSections, "mod.ct");
  TEST_CHECK(activeMod != nullptr && activeMod->state == NamespaceSectionState::Active);
  TEST_CHECK(IsBoolField(*activeMod, "primed", true));

  // Incompatible reinstall keeps retained state inactive with diagnostics.
  {
    TemporaryDirectory incompatibleTemp("ct_m9_lifecycle", "incompat_reinstall");
    CopyTree(std::filesystem::path(CTRoot), incompatibleTemp.path);
    const std::filesystem::path modPath = incompatibleTemp.path / "mod_ct.ctpkg";
    std::string modText = ReadText(modPath);
    modText +=
      "\npersistence_schema mod.ct 3\n  field integer charge 0 100\n  field text note 64\n"
      "  field bool primed\n  field integer extra 0 10\nend\n";
    WriteText(modPath, modText);
    Fixture incompatible;
    TEST_OK(LoadFixture(incompatibleTemp.path, CTCampaign, incompatible));
    SaveDocument keptCandidate;
    CompatibilityReport keptReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(resaved, *incompatible.resolved, incompatible.set.catalog,
                                                keptCandidate, keptReport));
    TEST_CHECK(keptReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    const NamespaceSection* kept = FindSection(keptCandidate.sections, "mod.ct");
    TEST_CHECK(kept != nullptr && kept->state == NamespaceSectionState::Inactive);
    TEST_CHECK(kept != nullptr && kept->schemaVersion == 2u);
  }

  // Explicit package replacement transfers state through an authorized migration.
  {
    TemporaryDirectory replacementTemp("ct_m9_lifecycle", "replacement");
    CopyTree(std::filesystem::path(CTRoot), replacementTemp.path);
    const std::filesystem::path mainPath = replacementTemp.path / "battle_ct_slice.ctpkg";
    std::string text = ReplaceOnce(ReadText(mainPath), "  root mod_ct\n", "  root mod_ct_replacement\n");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    WriteText(replacementTemp.path / "mod_ct_replacement.ctpkg",
              "format ct-authored-content-v1\npackage mod_ct_replacement\nversion 1.0.0\n"
              "contributor mod_replacement_team\nnamespace mod.ct2\n\n"
              "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2\n\n"
              "persistence_schema mod.ct2 1\n  field integer charge 0 100\n  field text memo 64\nend\n\n"
              "persistence_migration mod.ct 2 mod.ct2 1\n  rename note memo\n  remove primed\nend\n");
    Fixture replacement;
    TEST_OK(LoadFixture(replacementTemp.path, CTCampaign, replacement));
    SaveDocument replaced;
    CompatibilityReport replacementReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(document, *replacement.resolved, replacement.set.catalog, replaced,
                                                replacementReport));
    TEST_CHECK(replacementReport.disposition == CompatibilityDisposition::CompatibleAfterMigration);
    const NamespaceSection* moved = FindSection(replaced.sections, "mod.ct2");
    TEST_CHECK(moved != nullptr && moved->state == NamespaceSectionState::Active);
    if (moved == nullptr)
      return false;
    TEST_CHECK(moved->ownerPackage.Value() == "mod_ct_replacement");
    TEST_CHECK(moved->schemaVersion == 1u);
    TEST_CHECK(IsIntegerField(*moved, "charge", 4));
    TEST_CHECK(IsTextField(*moved, "memo", "camp"));
  }
  return true;
}

bool TestRetainedPackageVersionProvenance()
{
  Fixture original;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, original));
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(original, 51, BattleOptionsFor(original, CTScript), session));
  NamespaceSection mainSection;
  NamespaceSection modSection;
  ContentID blade;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", blade));
  TEST_OK(
    MakeNamespaceSection(original, "battle_ct_slice", "battle.ct",
                         {NamespaceField{"battles", std::int64_t{2}}, NamespaceField{"cleared", true},
                          NamespaceField{"last_location", std::string("storage")}, NamespaceField{"trophy", blade},
                          NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                         mainSection));
  TEST_OK(MakeNamespaceSection(original, "mod_ct", "mod.ct",
                               {NamespaceField{"charge", std::int64_t{4}}, NamespaceField{"note", std::string("camp")},
                                NamespaceField{"primed", true}},
                               modSection));
  TEST_CHECK(modSection.ownerPackageVersion.has_value() && modSection.ownerPackageVersion->Canonical() == "1.0.0");
  SaveDocument initial;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, original.resolved, original.set.catalog,
                                               {mainSection, modSection}, initial));

  const auto makeFixture = [](std::string_view name, bool removeMod,
                              const std::vector<std::pair<std::string, std::string>>& extraPackages,
                              const std::vector<std::string>& mainReplacements, Fixture& out) -> Status
  {
    TemporaryDirectory temp("ct_m9_provenance", name);
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    if (removeMod)
      std::filesystem::remove(temp.path / "mod_ct.ctpkg");
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string mainText = ReadText(mainPath);
    if (mainReplacements.empty() && removeMod)
    {
      mainText = ReplaceOnce(mainText, "  root mod_ct\n", "");
      if (mainText.empty())
        return Status::Error(ErrorCategory::Validation, "test.fixture", "Cannot remove mod_ct root");
    }
    else
    {
      for (const std::string& replacementRoot : mainReplacements)
      {
        mainText = ReplaceOnce(mainText, "  root mod_ct\n", replacementRoot);
        if (mainText.empty())
          return Status::Error(ErrorCategory::Validation, "test.fixture", "Cannot replace mod_ct root");
      }
    }
    WriteText(mainPath, mainText);
    for (const auto& [filename, text] : extraPackages)
      WriteText(temp.path / filename, text);
    return LoadFixture(temp.path, CTCampaign, out);
  };

  TemporaryDirectory storageTemp("ct_m9_provenance", "storage");
  const std::filesystem::path root = storageTemp.path / "saves";
  const PublicationResult initialPublication =
    CT::Persistence::SaveToSlot(root, original.campaign, "lifecycle", initial);
  TEST_OK(initialPublication.status);
  TEST_CHECK(IsSynchronizedPublication(initialPublication, 1u));
  session.reset();

  Fixture withoutMod;
  TEST_OK(makeFixture("removed", true, {}, {}, withoutMod));
  SaveDocument stored;
  TEST_OK(CT::Persistence::LoadFromSlot(root, original.campaign, "lifecycle", stored));
  std::unique_ptr<CampaignSession> absentSession;
  std::vector<NamespaceSection> absentSections;
  CampaignLoadOptions absentOptions;
  absentOptions.campaignOptions = BattleOptionsFor(withoutMod, CTScript);
  CompatibilityReport report;
  TEST_OK(CT::Persistence::LoadCampaignSave(stored, withoutMod.resolved, withoutMod.set.catalog, absentSession,
                                            absentSections, report, absentOptions));
  TEST_CHECK(report.disposition == CompatibilityDisposition::InactiveStateRetained);
  const NamespaceSection* inactive = FindSection(absentSections, "mod.ct");
  TEST_CHECK(inactive != nullptr && inactive->state == NamespaceSectionState::Inactive);
  if (inactive == nullptr)
    return false;
  TEST_CHECK(inactive->ownerPackage.Value() == "mod_ct");
  TEST_CHECK(inactive->ownerPackageVersion.has_value() && inactive->ownerPackageVersion->Canonical() == "1.0.0");
  TEST_CHECK(inactive->schemaVersion == 2u);
  TEST_CHECK(IsIntegerField(*inactive, "charge", 4));
  TEST_CHECK(IsTextField(*inactive, "note", "camp"));
  TEST_CHECK(IsBoolField(*inactive, "primed", true));

  // Repeated real storage save/load cycles keep inactive state, provenance and slot peer isolation.
  for (std::uint64_t cycle = 0; cycle < 2u; ++cycle)
  {
    const PublicationResult publication = CT::Persistence::SaveCampaignToSlot(
      root, "lifecycle", *absentSession, withoutMod.resolved, withoutMod.set.catalog, absentSections);
    TEST_OK(publication.status);
    TEST_CHECK(IsSynchronizedPublication(publication, 2u + cycle));
    absentSession.reset();
    SaveDocument cycled;
    TEST_OK(CT::Persistence::LoadFromSlot(root, original.campaign, "lifecycle", cycled));
    std::vector<NamespaceSection> restoredSections;
    TEST_OK(CT::Persistence::LoadCampaignFromSlot(root, original.campaign, "lifecycle", withoutMod.resolved,
                                                  withoutMod.set.catalog, absentSession, restoredSections, report,
                                                  absentOptions));
    const NamespaceSection* retained = FindSection(restoredSections, "mod.ct");
    TEST_CHECK(retained != nullptr && retained->state == NamespaceSectionState::Inactive);
    TEST_CHECK(retained != nullptr && retained->ownerPackageVersion.has_value() &&
               retained->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(retained != nullptr && IsIntegerField(*retained, "charge", 4));
    TEST_CHECK(retained != nullptr && IsTextField(*retained, "note", "camp"));
    absentSections = std::move(restoredSections);
  }
  absentSession.reset();
  SaveDocument retainedSave;
  TEST_OK(CT::Persistence::LoadFromSlot(root, original.campaign, "lifecycle", retainedSave));
  TEST_CHECK(std::none_of(retainedSave.envelope.packages.begin(), retainedSave.envelope.packages.end(),
                          [](const CT::Persistence::SavePackageRecord& record)
                          { return record.id.Value() == "mod_ct"; }));
  const NamespaceSection* retainedInDocument = FindSection(retainedSave.sections, "mod.ct");
  TEST_CHECK(retainedInDocument != nullptr && retainedInDocument->state == NamespaceSectionState::Inactive);
  TEST_CHECK(retainedInDocument != nullptr && retainedInDocument->ownerPackageVersion.has_value() &&
             retainedInDocument->ownerPackageVersion->Canonical() == "1.0.0");
  std::string canonicalRetained;
  TEST_OK(CT::Persistence::SerializeSaveDocument(retainedSave, canonicalRetained));
  TEST_CHECK(canonicalRetained.find("namespace \"mod.ct\" \"mod_ct\" 2 \"inactive\" \"1.0.0\"\n") != std::string::npos);
  const PublicationResult peerPublication =
    CT::Persistence::SaveToSlot(root, original.campaign, "retained_peer", retainedSave);
  TEST_OK(peerPublication.status);
  Fixture civicIsolation;
  TEST_OK(LoadFixture(std::filesystem::path(CivicRoot), CivicCampaign, civicIsolation));
  std::unique_ptr<CampaignSession> civicIsolationSession;
  TEST_OK(CreateCampaign(civicIsolation, 53, BattleOptionsFor(civicIsolation, CivicScript), civicIsolationSession));
  SaveDocument civicIsolationSave;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*civicIsolationSession, civicIsolation.resolved,
                                               civicIsolation.set.catalog, {}, civicIsolationSave));
  TEST_OK(CT::Persistence::SaveToSlot(root, civicIsolation.campaign, "civic_iso", civicIsolationSave).status);
  civicIsolationSession.reset();

  const std::string replacementBase =
    "format ct-authored-content-v1\npackage mod_ct_replacement\nversion 2.0.0\n"
    "contributor mod_replacement_team\nnamespace mod.ct\nnamespace mod.ct2\n\n";
  const std::string replacementSchema =
    "persistence_schema mod.ct 2\n  field integer charge 0 100\n  field text note 64\n  field bool primed\nend\n\n"
    "persistence_schema mod.ct2 1\n  field integer charge 0 100\n  field text memo 64\nend\n\n";
  const std::string replacementMigration =
    "persistence_migration mod.ct 2 mod.ct2 1\n  rename note memo\n  remove primed\nend\n";

  // Exact historical version replacement succeeds only after repeated absent save/load cycles.
  {
    Fixture replacement;
    TEST_OK(makeFixture(
      "replacement", true,
      {{"mod_ct_replacement.ctpkg", replacementBase + "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2\n\n" +
                                      replacementSchema + replacementMigration}},
      {"  root mod_ct_replacement\n"}, replacement));
    std::unique_ptr<CampaignSession> replacedSession;
    std::vector<NamespaceSection> replacedSections;
    CampaignLoadOptions replacementOptions;
    replacementOptions.campaignOptions = BattleOptionsFor(replacement, CTScript);
    CompatibilityReport replacementReport;
    TEST_OK(CT::Persistence::LoadCampaignSave(retainedSave, replacement.resolved, replacement.set.catalog,
                                              replacedSession, replacedSections, replacementReport,
                                              replacementOptions));
    TEST_CHECK(replacementReport.disposition == CompatibilityDisposition::CompatibleAfterMigration);
    TEST_CHECK(replacementReport.migrated);
    const NamespaceSection* moved = FindSection(replacedSections, "mod.ct2");
    TEST_CHECK(moved != nullptr && moved->state == NamespaceSectionState::Active);
    if (moved == nullptr)
      return false;
    TEST_CHECK(moved->ownerPackage.Value() == "mod_ct_replacement");
    TEST_CHECK(moved->ownerPackageVersion.has_value() && moved->ownerPackageVersion->Canonical() == "2.0.0");
    TEST_CHECK(moved->schemaVersion == 1u);
    TEST_CHECK(IsIntegerField(*moved, "charge", 4));
    TEST_CHECK(IsTextField(*moved, "memo", "camp"));

    // Migration publication with post-commit sync failure still publishes the migrated generation.
    StorageOptions syncFault;
    syncFault.faults.fault = StorageFault::DirectorySync;
    const PublicationResult migrationPublication =
      CT::Persistence::SaveCampaignToSlot(root, "migration_publication", *replacedSession, replacement.resolved,
                                          replacement.set.catalog, replacedSections, syncFault);
    TEST_CHECK(IsFailedAfterCommit(migrationPublication, "save.directory_sync_failed", 1u, false));
    SaveDocument migrationLoaded;
    TEST_OK(CT::Persistence::LoadFromSlot(root, original.campaign, "migration_publication", migrationLoaded));
    std::unique_ptr<CampaignSession> reloadedSession;
    std::vector<NamespaceSection> reloadedSections;
    CompatibilityReport reloadedReport;
    TEST_OK(CT::Persistence::LoadCampaignSave(migrationLoaded, replacement.resolved, replacement.set.catalog,
                                              reloadedSession, reloadedSections, reloadedReport, replacementOptions));
    const NamespaceSection* reloadedMoved = FindSection(reloadedSections, "mod.ct2");
    TEST_CHECK(reloadedMoved != nullptr && reloadedMoved->state == NamespaceSectionState::Active);
    TEST_CHECK(reloadedMoved != nullptr && reloadedMoved->ownerPackageVersion.has_value() &&
               reloadedMoved->ownerPackageVersion->Canonical() == "2.0.0");
    TEST_CHECK(reloadedMoved != nullptr && IsTextField(*reloadedMoved, "memo", "camp"));
    reloadedSession.reset();

    const PublicationResult finalPublication = CT::Persistence::SaveCampaignToSlot(
      root, "migrated_final", *replacedSession, replacement.resolved, replacement.set.catalog, replacedSections);
    TEST_OK(finalPublication.status);
    TEST_CHECK(IsSynchronizedPublication(finalPublication, 1u));
    replacedSession.reset();
    SaveDocument finalStored;
    TEST_OK(CT::Persistence::LoadFromSlot(root, original.campaign, "migrated_final", finalStored));
    std::vector<NamespaceSection> finalSections;
    TEST_OK(CT::Persistence::LoadCampaignFromSlot(root, original.campaign, "migrated_final", replacement.resolved,
                                                  replacement.set.catalog, replacedSession, finalSections,
                                                  reloadedReport, replacementOptions));
    const NamespaceSection* finalMoved = FindSection(finalSections, "mod.ct2");
    TEST_CHECK(finalMoved != nullptr && finalMoved->state == NamespaceSectionState::Active);
    TEST_CHECK(finalMoved != nullptr && finalMoved->ownerPackageVersion.has_value() &&
               finalMoved->ownerPackageVersion->Canonical() == "2.0.0");
    TEST_CHECK(finalMoved != nullptr && IsIntegerField(*finalMoved, "charge", 4) &&
               IsTextField(*finalMoved, "memo", "camp"));

    // A peer slot and another campaign remain isolated from migration publication.
    SaveDocument peer;
    TEST_OK(CT::Persistence::LoadFromSlot(root, original.campaign, "retained_peer", peer));
    const NamespaceSection* peerSection = FindSection(peer.sections, "mod.ct");
    TEST_CHECK(peerSection != nullptr && peerSection->state == NamespaceSectionState::Inactive);
    TEST_CHECK(peerSection != nullptr && peerSection->ownerPackageVersion.has_value() &&
               peerSection->ownerPackageVersion->Canonical() == "1.0.0");
    SaveDocument civicStillIsolated;
    TEST_OK(CT::Persistence::LoadFromSlot(root, civicIsolation.campaign, "civic_iso", civicStillIsolated));
    TEST_CHECK(civicStillIsolated.envelope.campaignID == civicIsolation.campaign);
  }

  // Wrong replacement version, missing migration chain and failed migration retain original state/provenance.
  {
    Fixture wrongVersion;
    TEST_OK(makeFixture(
      "wrong_version", true,
      {{"mod_ct_replacement.ctpkg", replacementBase + "persistence_replacement mod_ct 9.9.9 mod.ct mod.ct2\n\n" +
                                      replacementSchema + replacementMigration}},
      {"  root mod_ct_replacement\n"}, wrongVersion));
    SaveDocument candidate;
    CompatibilityReport wrongReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(retainedSave, *wrongVersion.resolved, wrongVersion.set.catalog,
                                                candidate, wrongReport));
    TEST_CHECK(wrongReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    const NamespaceSection* kept = FindSection(candidate.sections, "mod.ct");
    TEST_CHECK(kept != nullptr && kept->state == NamespaceSectionState::Inactive);
    TEST_CHECK(kept != nullptr && kept->ownerPackageVersion.has_value() &&
               kept->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(kept != nullptr && IsTextField(*kept, "note", "camp"));
    TEST_CHECK(FindSection(candidate.sections, "mod.ct2") == nullptr);

    Fixture noChain;
    TEST_OK(
      makeFixture("no_chain", true,
                  {{"mod_ct_replacement.ctpkg",
                    replacementBase + "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2\n\n" + replacementSchema}},
                  {"  root mod_ct_replacement\n"}, noChain));
    SaveDocument noChainCandidate;
    CompatibilityReport noChainReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(retainedSave, *noChain.resolved, noChain.set.catalog, noChainCandidate,
                                                noChainReport));
    TEST_CHECK(noChainReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    const NamespaceSection* noChainKept = FindSection(noChainCandidate.sections, "mod.ct");
    TEST_CHECK(noChainKept != nullptr && noChainKept->state == NamespaceSectionState::Inactive);
    TEST_CHECK(noChainKept != nullptr && noChainKept->ownerPackageVersion.has_value() &&
               noChainKept->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(FindSection(noChainCandidate.sections, "mod.ct2") == nullptr);

    Fixture failedMigration;
    TEST_OK(
      makeFixture("failed_migration", true,
                  {{"mod_ct_replacement.ctpkg",
                    replacementBase + "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2\n\n" + replacementSchema +
                      "persistence_migration mod.ct 2 mod.ct2 1\n  rename absent memo\nend\n"}},
                  {"  root mod_ct_replacement\n"}, failedMigration));
    SaveDocument failedCandidate;
    CompatibilityReport failedReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(retainedSave, *failedMigration.resolved, failedMigration.set.catalog,
                                                failedCandidate, failedReport));
    TEST_CHECK(failedReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    const NamespaceSection* sourcePreserved = FindSection(failedCandidate.sections, "mod.ct");
    TEST_CHECK(sourcePreserved != nullptr && sourcePreserved->state == NamespaceSectionState::Inactive);
    TEST_CHECK(sourcePreserved != nullptr && sourcePreserved->ownerPackageVersion.has_value() &&
               sourcePreserved->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(sourcePreserved != nullptr && sourcePreserved->schemaVersion == 2u);
    TEST_CHECK(sourcePreserved != nullptr && IsIntegerField(*sourcePreserved, "charge", 4) &&
               IsTextField(*sourcePreserved, "note", "camp") && IsBoolField(*sourcePreserved, "primed", true));
    TEST_CHECK(FindSection(failedCandidate.sections, "mod.ct2") == nullptr);
  }

  // Ambiguous replacement declarations cannot transfer inactive state.
  {
    const std::string otherReplacement =
      "format ct-authored-content-v1\npackage mod_ct_replacement_two\nversion 1.0.0\n"
      "contributor mod_replacement_team\nnamespace mod.ct2b\n\n"
      "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2b\n\n"
      "persistence_schema mod.ct2b 1\n  field integer charge 0 100\nend\n";
    Fixture ambiguous;
    TEST_OK(makeFixture(
      "ambiguous", true,
      {{"mod_ct_replacement.ctpkg", replacementBase + "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2\n\n" +
                                      replacementSchema + replacementMigration},
       {"mod_ct_replacement_two.ctpkg", otherReplacement}},
      {"  root mod_ct_replacement\n  root mod_ct_replacement_two\n"}, ambiguous));
    SaveDocument ambiguousCandidate;
    CompatibilityReport ambiguousReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(retainedSave, *ambiguous.resolved, ambiguous.set.catalog,
                                                ambiguousCandidate, ambiguousReport));
    TEST_CHECK(ambiguousReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    const NamespaceSection* ambiguousKept = FindSection(ambiguousCandidate.sections, "mod.ct");
    TEST_CHECK(ambiguousKept != nullptr && ambiguousKept->state == NamespaceSectionState::Inactive);
    TEST_CHECK(ambiguousKept != nullptr && ambiguousKept->ownerPackageVersion.has_value() &&
               ambiguousKept->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(FindSection(ambiguousCandidate.sections, "mod.ct2") == nullptr);
    TEST_CHECK(FindSection(ambiguousCandidate.sections, "mod.ct2b") == nullptr);
  }

  // Compatible reinstallation reactivates retained state; incompatible reinstallation keeps it inactive.
  {
    std::unique_ptr<CampaignSession> reinstalledSession;
    std::vector<NamespaceSection> reinstalledSections;
    CampaignLoadOptions reinstallOptions;
    reinstallOptions.campaignOptions = BattleOptionsFor(original, CTScript);
    CompatibilityReport reinstallReport;
    TEST_OK(CT::Persistence::LoadCampaignSave(retainedSave, original.resolved, original.set.catalog, reinstalledSession,
                                              reinstalledSections, reinstallReport, reinstallOptions));
    TEST_CHECK(reinstallReport.disposition == CompatibilityDisposition::DirectlyCompatible);
    const NamespaceSection* reactivated = FindSection(reinstalledSections, "mod.ct");
    TEST_CHECK(reactivated != nullptr && reactivated->state == NamespaceSectionState::Active);
    TEST_CHECK(reactivated != nullptr && reactivated->ownerPackageVersion.has_value() &&
               reactivated->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(reactivated != nullptr && IsIntegerField(*reactivated, "charge", 4) &&
               IsTextField(*reactivated, "note", "camp") && IsBoolField(*reactivated, "primed", true));
    SaveDocument reactivatedSave;
    TEST_OK(CT::Persistence::CaptureCampaignSave(*reinstalledSession, original.resolved, original.set.catalog,
                                                 reinstalledSections, reactivatedSave));
    std::string reactivatedText;
    TEST_OK(CT::Persistence::SerializeSaveDocument(reactivatedSave, reactivatedText));
    SaveDocument reactivatedParsed;
    TEST_OK(CT::Persistence::ParseSaveDocument(reactivatedText, reactivatedParsed));
    std::unique_ptr<CampaignSession> reactivatedRestored;
    std::vector<NamespaceSection> reactivatedRestoredSections;
    TEST_OK(CT::Persistence::LoadCampaignSave(reactivatedParsed, original.resolved, original.set.catalog,
                                              reactivatedRestored, reactivatedRestoredSections, reinstallReport,
                                              reinstallOptions));
    const NamespaceSection* reactivatedReloaded = FindSection(reactivatedRestoredSections, "mod.ct");
    TEST_CHECK(reactivatedReloaded != nullptr && reactivatedReloaded->state == NamespaceSectionState::Active);
    TEST_CHECK(reactivatedReloaded != nullptr && reactivatedReloaded->ownerPackageVersion.has_value() &&
               reactivatedReloaded->ownerPackageVersion->Canonical() == "1.0.0");

    TemporaryDirectory incompatibleTemp("ct_m9_provenance", "incompatible_reinstall");
    CopyTree(std::filesystem::path(CTRoot), incompatibleTemp.path);
    const std::filesystem::path modPath = incompatibleTemp.path / "mod_ct.ctpkg";
    std::string modText = ReadText(modPath);
    modText += "\npersistence_schema mod.ct 3\n  field integer charge 0 100\nend\n";
    WriteText(modPath, modText);
    Fixture incompatible;
    TEST_OK(LoadFixture(incompatibleTemp.path, CTCampaign, incompatible));
    SaveDocument incompatibleCandidate;
    CompatibilityReport incompatibleReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(retainedSave, *incompatible.resolved, incompatible.set.catalog,
                                                incompatibleCandidate, incompatibleReport));
    TEST_CHECK(incompatibleReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    const NamespaceSection* incompatKept = FindSection(incompatibleCandidate.sections, "mod.ct");
    TEST_CHECK(incompatKept != nullptr && incompatKept->state == NamespaceSectionState::Inactive);
    TEST_CHECK(incompatKept != nullptr && incompatKept->schemaVersion == 2u);
    TEST_CHECK(incompatKept != nullptr && incompatKept->ownerPackageVersion.has_value() &&
               incompatKept->ownerPackageVersion->Canonical() == "1.0.0");
  }

  // Two retained namespaces preserve distinct historical package versions.
  {
    TemporaryDirectory multiTemp("ct_m9_provenance", "multiple_versions");
    CopyTree(std::filesystem::path(CTRoot), multiTemp.path);
    const std::filesystem::path mainPath = multiTemp.path / "battle_ct_slice.ctpkg";
    std::string mainText = ReplaceOnce(ReadText(mainPath), "  root mod_ct\n", "  root mod_ct\n  root mod_aux\n");
    TEST_CHECK(!mainText.empty());
    WriteText(mainPath, mainText);
    WriteText(multiTemp.path / "mod_aux.ctpkg",
              "format ct-authored-content-v1\npackage mod_aux\nversion 2.3.4\n"
              "contributor mod_aux_team\nnamespace aux.state\n\n"
              "persistence_schema aux.state 1\n  field integer count 0 100\nend\n");
    Fixture withAux;
    TEST_OK(LoadFixture(multiTemp.path, CTCampaign, withAux));
    std::unique_ptr<CampaignSession> multiSession;
    TEST_OK(CreateCampaign(withAux, 52, BattleOptionsFor(withAux, CTScript), multiSession));
    NamespaceSection auxSection;
    TEST_OK(
      MakeNamespaceSection(withAux, "mod_aux", "aux.state", {NamespaceField{"count", std::int64_t{7}}}, auxSection));
    SaveDocument multiDocument;
    TEST_OK(CT::Persistence::CaptureCampaignSave(*multiSession, withAux.resolved, withAux.set.catalog,
                                                 {modSection, auxSection}, multiDocument));
    TEST_OK(CT::Persistence::SaveToSlot(root, withAux.campaign, "multi_versions", multiDocument).status);
    multiSession.reset();
    std::filesystem::remove(multiTemp.path / "mod_ct.ctpkg");
    std::filesystem::remove(multiTemp.path / "mod_aux.ctpkg");
    std::string removedMain = ReplaceOnce(ReadText(mainPath), "  root mod_ct\n  root mod_aux\n", "");
    TEST_CHECK(!removedMain.empty());
    WriteText(mainPath, removedMain);
    Fixture withoutBoth;
    TEST_OK(LoadFixture(multiTemp.path, CTCampaign, withoutBoth));
    for (std::uint64_t cycle = 0; cycle < 2u; ++cycle)
    {
      SaveDocument multiStored;
      TEST_OK(CT::Persistence::LoadFromSlot(root, withAux.campaign, "multi_versions", multiStored));
      std::unique_ptr<CampaignSession> multiRestored;
      std::vector<NamespaceSection> multiSections;
      CampaignLoadOptions multiOptions;
      multiOptions.campaignOptions = BattleOptionsFor(withoutBoth, CTScript);
      CompatibilityReport multiReport;
      TEST_OK(CT::Persistence::LoadCampaignSave(multiStored, withoutBoth.resolved, withoutBoth.set.catalog,
                                                multiRestored, multiSections, multiReport, multiOptions));
      TEST_CHECK(multiReport.disposition == CompatibilityDisposition::InactiveStateRetained);
      const NamespaceSection* retainedMod = FindSection(multiSections, "mod.ct");
      const NamespaceSection* retainedAux = FindSection(multiSections, "aux.state");
      TEST_CHECK(retainedMod != nullptr && retainedMod->ownerPackageVersion.has_value() &&
                 retainedMod->ownerPackageVersion->Canonical() == "1.0.0");
      TEST_CHECK(retainedAux != nullptr && retainedAux->ownerPackageVersion.has_value() &&
                 retainedAux->ownerPackageVersion->Canonical() == "2.3.4");
      TEST_CHECK(retainedMod != nullptr && IsTextField(*retainedMod, "note", "camp"));
      TEST_CHECK(retainedAux != nullptr && IsIntegerField(*retainedAux, "count", 7));
      const PublicationResult resaved = CT::Persistence::SaveCampaignToSlot(
        root, "multi_versions", *multiRestored, withoutBoth.resolved, withoutBoth.set.catalog, multiSections);
      TEST_OK(resaved.status);
      multiRestored.reset();
      TEST_CHECK(IsSynchronizedPublication(resaved, 2u + cycle));
    }
    SaveDocument finalMulti;
    TEST_OK(CT::Persistence::LoadFromSlot(root, withAux.campaign, "multi_versions", finalMulti));
    const NamespaceSection* finalMod = FindSection(finalMulti.sections, "mod.ct");
    const NamespaceSection* finalAux = FindSection(finalMulti.sections, "aux.state");
    TEST_CHECK(finalMod != nullptr && finalMod->ownerPackageVersion.has_value() &&
               finalMod->ownerPackageVersion->Canonical() == "1.0.0");
    TEST_CHECK(finalAux != nullptr && finalAux->ownerPackageVersion.has_value() &&
               finalAux->ownerPackageVersion->Canonical() == "2.3.4");
    TEST_CHECK(std::none_of(finalMulti.envelope.packages.begin(), finalMulti.envelope.packages.end(),
                            [](const CT::Persistence::SavePackageRecord& record)
                            { return record.id.Value() == "mod_ct" || record.id.Value() == "mod_aux"; }));
  }

  // Legacy input recovers provenance from an envelope record when present and diagnoses absence otherwise.
  {
    std::string activeText = SerializeOrDie(initial);
    const std::string activeNeedle = "namespace \"mod.ct\" \"mod_ct\" 2 \"active\" \"1.0.0\"\n";
    const std::size_t activeLine = activeText.find(activeNeedle);
    TEST_CHECK(activeLine != std::string::npos);
    activeText.replace(activeLine, activeNeedle.size(), "namespace \"mod.ct\" \"mod_ct\" 2 \"active\"\n");
    SaveDocument legacyActive;
    TEST_OK(CT::Persistence::ParseSaveDocument(Rehash(activeText), legacyActive));
    const NamespaceSection* legacySection = FindSection(legacyActive.sections, "mod.ct");
    TEST_CHECK(legacySection != nullptr && legacySection->ownerPackageVersion.has_value() &&
               legacySection->ownerPackageVersion->Canonical() == "1.0.0");

    std::string legacyRetainedText = canonicalRetained;
    const std::string retainedNeedle = "namespace \"mod.ct\" \"mod_ct\" 2 \"inactive\" \"1.0.0\"\n";
    const std::size_t retainedLine = legacyRetainedText.find(retainedNeedle);
    TEST_CHECK(retainedLine != std::string::npos);
    legacyRetainedText.replace(retainedLine, retainedNeedle.size(), "namespace \"mod.ct\" \"mod_ct\" 2 \"inactive\"\n");
    SaveDocument legacyRetained;
    TEST_OK(CT::Persistence::ParseSaveDocument(Rehash(legacyRetainedText), legacyRetained));
    const NamespaceSection* legacyMissing = FindSection(legacyRetained.sections, "mod.ct");
    TEST_CHECK(legacyMissing != nullptr && !legacyMissing->ownerPackageVersion.has_value());
    Fixture replacement;
    TEST_OK(makeFixture(
      "legacy_replacement", true,
      {{"mod_ct_replacement.ctpkg", replacementBase + "persistence_replacement mod_ct 1.0.0 mod.ct mod.ct2\n\n" +
                                      replacementSchema + replacementMigration}},
      {"  root mod_ct_replacement\n"}, replacement));
    SaveDocument legacyCandidate;
    CompatibilityReport legacyReport;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(legacyRetained, *replacement.resolved, replacement.set.catalog,
                                                legacyCandidate, legacyReport));
    TEST_CHECK(legacyReport.disposition == CompatibilityDisposition::InactiveStateRetained);
    bool hasMissingProvenance = false;
    for (const CT::Core::Diagnostic& diagnostic : legacyReport.diagnostics)
      hasMissingProvenance = hasMissingProvenance || diagnostic.code == "save.missing_package_provenance";
    TEST_CHECK(hasMissingProvenance);
    TEST_CHECK(FindSection(legacyCandidate.sections, "mod.ct2") == nullptr);
    const NamespaceSection* legacyKept = FindSection(legacyCandidate.sections, "mod.ct");
    TEST_CHECK(legacyKept != nullptr && !legacyKept->ownerPackageVersion.has_value());

    std::string malformedText = canonicalRetained;
    const std::string malformedNeedle = "\"inactive\" \"1.0.0\"\n";
    const std::size_t malformedVersion = malformedText.find(malformedNeedle);
    TEST_CHECK(malformedVersion != std::string::npos);
    malformedText.replace(malformedVersion, malformedNeedle.size(), "\"inactive\" \"bad\"\n");
    SaveDocument malformedParsed;
    TEST_ERROR(CT::Persistence::ParseSaveDocument(Rehash(malformedText), malformedParsed), ErrorCategory::Validation,
               "save.invalid_version");
  }

  // Malformed and inconsistent in-memory provenance is defensively rejected.
  {
    SaveDocument invalidVersion = retainedSave;
    invalidVersion.sections.front().ownerPackageVersion = CT::Content::PackageVersion{};
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(invalidVersion), ErrorCategory::Validation,
               "save.invalid_section_provenance");
    SaveDocument inconsistent = initial;
    CT::Content::PackageVersion otherVersion;
    TEST_OK(CT::Content::PackageVersion::Parse("2.0.0", otherVersion));
    for (NamespaceSection& section : inconsistent.sections)
      if (section.nameSpace.Value() == "mod.ct")
        section.ownerPackageVersion = otherVersion;
    TEST_ERROR(CT::Persistence::ValidateSaveDocument(inconsistent), ErrorCategory::Validation,
               "save.inconsistent_section_provenance");
  }
  return true;
}

bool TestProfilesAuthoredExtensibilityAndLifecycle()
{
  Fixture ctFixture;
  Fixture civicFixture;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, ctFixture));
  TEST_OK(LoadFixture(std::filesystem::path(CivicRoot), CivicCampaign, civicFixture));
  TEST_CHECK(ctFixture.resolved->ProfileName() == "battle_ct_slice");
  TEST_CHECK(civicFixture.resolved->ProfileName() == "battle_civic_slice");

  // CT profile: complete a battle, save roster/progression/equipment state and restore.
  std::unique_ptr<CampaignSession> ctSession;
  TEST_OK(CreateCampaign(ctFixture, 9, BattleOptionsFor(ctFixture, CTScript), ctSession));
  TEST_OK(ApplyCompletedBattle(*ctSession, ctFixture, CTProvider, CTEncounter, CTScript, 11));
  TEST_CHECK(!ctSession->BattleCampaignState().roster.empty());
  NamespaceSection ctSection;
  ContentID blade;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", blade));
  TEST_OK(MakeNamespaceSection(ctFixture, "battle_ct_slice", "battle.ct",
                               {NamespaceField{"battles", std::int64_t{5}}, NamespaceField{"cleared", true},
                                NamespaceField{"last_location", std::string("arena")}, NamespaceField{"trophy", blade},
                                NamespaceField{"wins", std::int64_t{2}}, NamespaceField{"streak", std::int64_t{1}}},
                               ctSection));
  SaveDocument ctSave;
  TEST_OK(
    CT::Persistence::CaptureCampaignSave(*ctSession, ctFixture.resolved, ctFixture.set.catalog, {ctSection}, ctSave));
  std::string ctText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(ctSave, ctText));
  SaveDocument ctParsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(ctText, ctParsed));
  CampaignLoadOptions ctLoadOptions;
  ctLoadOptions.campaignOptions = BattleOptionsFor(ctFixture, CTScript);
  std::unique_ptr<CampaignSession> ctRestored;
  std::vector<NamespaceSection> ctSections;
  CompatibilityReport ctReport;
  TEST_OK(CT::Persistence::LoadCampaignSave(ctParsed, ctFixture.resolved, ctFixture.set.catalog, ctRestored, ctSections,
                                            ctReport, ctLoadOptions));
  TEST_CHECK(ctRestored->SemanticFingerprint() == ctSession->SemanticFingerprint());
  TEST_CHECK(ctRestored->BattleCampaignState() == ctSession->BattleCampaignState());

  // Civic profile: materially different rules, resources, equipment, state schema and namespaced package state.
  std::unique_ptr<CampaignSession> civicSession;
  TEST_OK(CreateCampaign(civicFixture, 13, BattleOptionsFor(civicFixture, CivicScript), civicSession));
  TEST_OK(ApplyCompletedBattle(*civicSession, civicFixture, CivicProvider, CivicEncounter, CivicScript, 17));
  TEST_CHECK(!civicSession->BattleCampaignState().roster.empty());
  TEST_CHECK(civicSession->BattleCampaignState().roster.front().character.Canonical() !=
             ctSession->BattleCampaignState().roster.front().character.Canonical());
  NamespaceSection civicBattleSection;
  NamespaceSection civicModSection;
  TEST_OK(MakeNamespaceSection(civicFixture, "battle_civic_slice", "battle.civic",
                               {NamespaceField{"favors", std::int64_t{9}}, NamespaceField{"ratified", true},
                                NamespaceField{"motion_title", std::string("harbor")},
                                NamespaceField{"amendments", std::int64_t{2}}},
                               civicBattleSection));
  TEST_OK(MakeNamespaceSection(civicFixture, "mod_civic", "mod.civic",
                               {NamespaceField{"favors", std::int64_t{3}}, NamespaceField{"ratified", false},
                                NamespaceField{"motion_title", std::string("memo")},
                                NamespaceField{"amendments", std::int64_t{1}}},
                               civicModSection));
  SaveDocument civicSave;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*civicSession, civicFixture.resolved, civicFixture.set.catalog,
                                               {civicBattleSection, civicModSection}, civicSave));
  TEST_CHECK(civicSave.envelope.profileName == "battle_civic_slice");
  std::string civicText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(civicSave, civicText));
  SaveDocument civicParsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(civicText, civicParsed));
  CampaignLoadOptions civicLoadOptions;
  civicLoadOptions.campaignOptions = BattleOptionsFor(civicFixture, CivicScript);
  std::unique_ptr<CampaignSession> civicRestored;
  std::vector<NamespaceSection> civicSections;
  CompatibilityReport civicReport;
  TEST_OK(CT::Persistence::LoadCampaignSave(civicParsed, civicFixture.resolved, civicFixture.set.catalog, civicRestored,
                                            civicSections, civicReport, civicLoadOptions));
  TEST_CHECK(civicRestored->SemanticFingerprint() == civicSession->SemanticFingerprint());
  TEST_CHECK(civicRestored->BattleCampaignState() == civicSession->BattleCampaignState());
  TEST_CHECK(civicSections.size() == 2u);

  // Authored schema evolution without modifying or rebuilding C++.
  {
    TemporaryDirectory temp("ct_m9_profile", "civic_v4");
    CopyTree(std::filesystem::path(CivicRoot), temp.path);
    const std::filesystem::path civicPath = temp.path / "battle_civic_slice.ctpkg";
    std::string text = ReadText(civicPath);
    text +=
      "\npersistence_schema battle.civic 4\n  field integer favors 0 500\n  field bool ratified\n"
      "  field text motion_title 64\n  field integer amendments 0 50\n  field text motto 64\nend\n\n"
      "persistence_migration battle.civic 3 battle.civic 4\n  add text motto \"ready\" 64\nend\n";
    WriteText(civicPath, text);
    Fixture evolved;
    TEST_OK(LoadFixture(temp.path, CivicCampaign, evolved));
    SaveDocument candidate;
    CompatibilityReport report;
    TEST_OK(CT::Persistence::PrepareSaveForLoad(civicSave, *evolved.resolved, evolved.set.catalog, candidate, report));
    TEST_CHECK(report.disposition == CompatibilityDisposition::CompatibleAfterMigration);
    const NamespaceSection* migrated = FindSection(candidate.sections, "battle.civic");
    TEST_CHECK(migrated != nullptr && migrated->schemaVersion == 4u);
    TEST_CHECK(migrated != nullptr && IsTextField(*migrated, "motto", "ready"));
  }

  // Profile transition and profile version mismatch are explicitly refused.
  {
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(ctSave, *civicFixture.resolved, civicFixture.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::UnsupportedProfileTransition);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.profile_transition");
  }
  {
    TemporaryDirectory temp("ct_m9_profile", "profile_version");
    CopyTree(std::filesystem::path(CTRoot), temp.path);
    const std::filesystem::path mainPath = temp.path / "battle_ct_slice.ctpkg";
    std::string text =
      ReplaceOnce(ReadText(mainPath), "persistence_profile battle_ct_slice 1", "persistence_profile battle_ct_slice 2");
    TEST_CHECK(!text.empty());
    WriteText(mainPath, text);
    Fixture target;
    TEST_OK(LoadFixture(temp.path, CTCampaign, target));
    SaveDocument candidate;
    CompatibilityReport report;
    const Status status =
      CT::Persistence::PrepareSaveForLoad(ctSave, *target.resolved, target.set.catalog, candidate, report);
    TEST_CHECK(!status.IsOk());
    TEST_CHECK(report.disposition == CompatibilityDisposition::UnsupportedProfileTransition);
    TEST_CHECK(!report.diagnostics.empty() && report.diagnostics.front().code == "save.profile_version");
  }

  // Completed campaign lifecycle round-trips; terminated campaign refuses capture.
  {
    TemporaryDirectory temp("ct_m9_profile", "completed");
    const std::string packageText = R"PKG(format ct-authored-content-v1
package complete_pkg
version 1.0.0
contributor complete_author
namespace complete.ns

definition complete.ns:campaign.definition/complete
  label "Complete campaign"
  profile "complete_profile"
  root complete_pkg
  bootstrap complete.ns:campaign.bootstrap/start
end

definition complete.ns:campaign.bootstrap/start
  label "Start"
  stage complete.ns:campaign.stage/run
end

definition complete.ns:campaign.stage/run
  label "Run"
  transition finish
    target complete.ns:campaign.outcome/done
  end
end

definition complete.ns:campaign.outcome/done
  label "Done"
  success true
end

persistence_profile complete_profile 1

persistence_schema complete.ns 1
  field integer score 0 10
end
)PKG";
    WriteText(temp.path / "complete_pkg.ctpkg", packageText);
    Fixture complete;
    TEST_OK(LoadFixture(temp.path, "complete.ns:campaign.definition/complete", complete));
    std::unique_ptr<CampaignSession> completed;
    TEST_OK(CreateCampaign(complete, 4, MakeOptions(complete), completed));
    TEST_OK(completed->SubmitInput("finish"));
    TEST_CHECK(completed->Lifecycle() == CampaignLifecycle::Completed);
    NamespaceSection section;
    TEST_OK(MakeNamespaceSection(complete, "complete_pkg", "complete.ns", {NamespaceField{"score", std::int64_t{7}}},
                                 section));
    SaveDocument completedSave;
    TEST_OK(CT::Persistence::CaptureCampaignSave(*completed, complete.resolved, complete.set.catalog, {section},
                                                 completedSave));
    TEST_CHECK(completedSave.campaign.lifecycle == CampaignLifecycle::Completed);
    std::string text;
    TEST_OK(CT::Persistence::SerializeSaveDocument(completedSave, text));
    SaveDocument parsed;
    TEST_OK(CT::Persistence::ParseSaveDocument(text, parsed));
    CampaignLoadOptions completedLoad;
    completedLoad.campaignOptions = MakeOptions(complete);
    std::unique_ptr<CampaignSession> restored;
    std::vector<NamespaceSection> restoredSections;
    CompatibilityReport report;
    TEST_OK(CT::Persistence::LoadCampaignSave(parsed, complete.resolved, complete.set.catalog, restored,
                                              restoredSections, report, completedLoad));
    TEST_CHECK(restored->Lifecycle() == CampaignLifecycle::Completed);
    TEST_CHECK(restored->Outcome() == completed->Outcome());
    TEST_ERROR(restored->SubmitInput("finish"), ErrorCategory::Refused, "campaign.completed");
    TEST_ERROR(completed->Terminate(), ErrorCategory::Refused, "campaign.completed");
    // A fresh active session can be terminated and refused capture.
    std::unique_ptr<CampaignSession> terminated;
    TEST_OK(CreateCampaign(complete, 4, MakeOptions(complete), terminated));
    TEST_OK(terminated->Terminate());
    SaveDocument refused;
    TEST_ERROR(CT::Persistence::CaptureCampaignSave(*terminated, complete.resolved, complete.set.catalog, {}, refused),
               ErrorCategory::Refused, "campaign.terminated");
  }
  return true;
}

bool TestRNGFailureAndActiveSessionIsolation()
{
  Fixture fixture;
  TEST_OK(LoadFixture(std::filesystem::path(CTRoot), CTCampaign, fixture));
  CampaignLoadOptions loadOptions;
  loadOptions.campaignOptions = BattleOptionsFor(fixture, CTScript);
  std::unique_ptr<CampaignSession> session;
  TEST_OK(CreateCampaign(fixture, 42, BattleOptionsFor(fixture, CTScript), session));
  NamespaceSection section;
  ContentID blade;
  TEST_OK(ParseID("battle.ct:battle.equipment/blade", blade));
  TEST_OK(
    MakeNamespaceSection(fixture, "battle_ct_slice", "battle.ct",
                         {NamespaceField{"battles", std::int64_t{2}}, NamespaceField{"cleared", true},
                          NamespaceField{"last_location", std::string("outpost")}, NamespaceField{"trophy", blade},
                          NamespaceField{"wins", std::int64_t{1}}, NamespaceField{"streak", std::int64_t{0}}},
                         section));
  SaveDocument valid;
  TEST_OK(CT::Persistence::CaptureCampaignSave(*session, fixture.resolved, fixture.set.catalog, {section}, valid));
  std::unique_ptr<CampaignSession> active;
  std::vector<NamespaceSection> activeSections;
  CompatibilityReport activeReport;
  TEST_OK(CT::Persistence::LoadCampaignSave(valid, fixture.resolved, fixture.set.catalog, active, activeSections,
                                            activeReport, loadOptions));
  const std::uint64_t activeFingerprint = active->SemanticFingerprint();

  // RNG restoration failure leaves the existing active session and outputs unchanged.
  SaveDocument broken = valid;
  broken.campaign.simulation.rngStreams.clear();
  std::string brokenText;
  TEST_OK(CT::Persistence::SerializeSaveDocument(broken, brokenText));
  SaveDocument brokenParsed;
  TEST_OK(CT::Persistence::ParseSaveDocument(brokenText, brokenParsed));
  CompatibilityReport failedReport;
  std::vector<NamespaceSection> unchangedSections = activeSections;
  const Status failed = CT::Persistence::LoadCampaignSave(brokenParsed, fixture.resolved, fixture.set.catalog, active,
                                                          unchangedSections, failedReport, loadOptions);
  TEST_CHECK(!failed.IsOk());
  TEST_CHECK(failedReport.disposition == CompatibilityDisposition::InvalidSavedState);
  TEST_CHECK(active != nullptr);
  TEST_CHECK(active->SemanticFingerprint() == activeFingerprint);
  TEST_CHECK(unchangedSections.size() == activeSections.size());

  // Restoring through a slot with malformed content leaves the active session unchanged.
  TemporaryDirectory temp("ct_m9_rng", "broken_slot");
  const std::filesystem::path root = temp.path / "saves";
  TEST_OK(CT::Persistence::SaveToSlot(root, fixture.campaign, "good", valid).status);
  SaveDocument loaded;
  TEST_OK(CT::Persistence::LoadFromSlot(root, fixture.campaign, "good", loaded));
  TEST_CHECK(loaded.envelope.generation == 1u);
  std::filesystem::path directory = temp.path / "slot";
  TEST_OK(CT::Persistence::BuildSlotDirectory(root, fixture.campaign, "good", directory));
  WriteText(directory / "current.save", brokenText.substr(0u, brokenText.size() / 2u));
  CompatibilityReport slotReport;
  const Status slotFailed =
    CT::Persistence::LoadCampaignFromSlot(root, fixture.campaign, "good", fixture.resolved, fixture.set.catalog, active,
                                          unchangedSections, slotReport, loadOptions);
  TEST_CHECK(!slotFailed.IsOk());
  TEST_CHECK(active != nullptr && active->SemanticFingerprint() == activeFingerprint);
  return true;
}

} // namespace

int main()
{
  bool ok = true;
  ok = TestSaveRoundTripAndEligibility() && ok;
  ok = TestFieldAndPresentationBoundaries() && ok;
  ok = TestStoragePublicationAndRecovery() && ok;
  ok = TestSlotIsolationAndSecurity() && ok;
  ok = TestDefensiveParsingAndNegativeValidation() && ok;
  ok = TestCompatibilityAndMigration() && ok;
  ok = TestNamespaceLifecycleAndReplacement() && ok;
  ok = TestRetainedPackageVersionProvenance() && ok;
  ok = TestProfilesAuthoredExtensibilityAndLifecycle() && ok;
  ok = TestRNGFailureAndActiveSessionIsolation() && ok;
  if (ok)
    std::println("m9-persistence: all checks passed");
  return ok ? 0 : 1;
}
