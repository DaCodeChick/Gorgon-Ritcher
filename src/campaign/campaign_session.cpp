#include <ct/campaign/campaign_session.hpp>
#include <ct/core/fixed_width.hpp>
#include <ct/core/hash.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace CT::Campaign
{
namespace
{

constexpr std::string_view CampaignStream = "campaign";

Core::Status InvalidCampaign(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, std::move(code), std::move(message));
}

Core::Status InvalidState(std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "campaign.invalid_state", std::move(message));
}

Core::Status Refused(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Refused, std::move(code), std::move(message));
}

Core::Status Contextualize(Core::Status status, const Content::ContentID& campaignID)
{
  if (status.IsOk())
    return status;
  const auto& diagnostics = status.Diagnostics();
  if (diagnostics.empty())
    return status;
  return Core::Status::Error(diagnostics.front().category, diagnostics.front().code,
                             "Campaign '" + campaignID.Canonical() + "': " + diagnostics.front().message);
}

std::string_view FamilyFor(Content::CampaignConditionKind kind) noexcept
{
  switch (kind)
  {
    case Content::CampaignConditionKind::FlagEquals:
      return Content::CampaignFlagFamily;
    case Content::CampaignConditionKind::CounterAtLeast:
    case Content::CampaignConditionKind::CounterAtMost:
    case Content::CampaignConditionKind::CounterEquals:
      return Content::CampaignCounterFamily;
  }
  return Content::CampaignCounterFamily;
}

std::string_view FamilyFor(Content::CampaignEffectKind kind) noexcept
{
  switch (kind)
  {
    case Content::CampaignEffectKind::FlagSet:
      return Content::CampaignFlagFamily;
    case Content::CampaignEffectKind::CounterAdd:
    case Content::CampaignEffectKind::CounterSet:
      return Content::CampaignCounterFamily;
  }
  return Content::CampaignCounterFamily;
}

Core::Status CheckReferenceFamily(const Content::ContentReference& reference, std::string_view expectedFamily,
                                  const std::string& context)
{
  if (!reference.StructurallyValid())
    return InvalidCampaign("content.invalid_campaign_definition", context + " has a structurally invalid reference");
  if (reference.expectedFamily.Value() != expectedFamily)
    return InvalidCampaign("content.invalid_campaign_definition",
                           context + " expects family '" + std::string(reference.expectedFamily.Value()) +
                             "' but requires '" + std::string(expectedFamily) + "'");
  if (reference.target.Family().Value() != expectedFamily)
    return InvalidCampaign("content.invalid_campaign_definition",
                           context + " targets identity '" + reference.target.Canonical() + "' whose family is '" +
                             reference.target.Family().Value() + "' instead of '" + std::string(expectedFamily) + "'");
  return Core::Status::Ok();
}

CampaignStateCounter* FindCounter(std::vector<CampaignStateCounter>& counters, const Content::ContentID& id) noexcept
{
  const auto iterator =
    std::lower_bound(counters.begin(), counters.end(), id,
                     [](const CampaignStateCounter& entry, const Content::ContentID& key) { return entry.id < key; });
  if (iterator == counters.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

const CampaignStateCounter* FindCounter(const std::vector<CampaignStateCounter>& counters,
                                        const Content::ContentID& id) noexcept
{
  const auto iterator =
    std::lower_bound(counters.begin(), counters.end(), id,
                     [](const CampaignStateCounter& entry, const Content::ContentID& key) { return entry.id < key; });
  if (iterator == counters.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

CampaignStateFlag* FindFlag(std::vector<CampaignStateFlag>& flags, const Content::ContentID& id) noexcept
{
  const auto iterator =
    std::lower_bound(flags.begin(), flags.end(), id,
                     [](const CampaignStateFlag& entry, const Content::ContentID& key) { return entry.id < key; });
  if (iterator == flags.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

const CampaignStateFlag* FindFlag(const std::vector<CampaignStateFlag>& flags, const Content::ContentID& id) noexcept
{
  const auto iterator =
    std::lower_bound(flags.begin(), flags.end(), id,
                     [](const CampaignStateFlag& entry, const Content::ContentID& key) { return entry.id < key; });
  if (iterator == flags.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

const Content::CampaignCounterDefinition* FindCounterDefinition(const Content::ResolvedContent& resolved,
                                                                const Content::ContentID& id) noexcept
{
  const auto* definition = resolved.Find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<Content::CampaignCounterDefinition>(definition);
}

const Content::CampaignFlagDefinition* FindFlagDefinition(const Content::ResolvedContent& resolved,
                                                          const Content::ContentID& id) noexcept
{
  const auto* definition = resolved.Find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<Content::CampaignFlagDefinition>(definition);
}

Core::Status ValidateStageTransitionTargets(const Content::ResolvedContent& resolved,
                                            const Content::CampaignStageDefinition& stage,
                                            const Content::ContentID& campaignID)
{
  for (const Content::CampaignTransition& transition : stage.transitions)
  {
    const std::string transitionContext = "Stage '" + stage.id.Canonical() + "' input '" + transition.input + "'";
    if (!transition.target.StructurallyValid())
      return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                      "': " + transitionContext +
                                                                      " has a structurally invalid target reference");
    const std::string_view targetFamily = transition.target.target.Family().Value();
    if (targetFamily != Content::CampaignStageFamily && targetFamily != Content::CampaignOutcomeFamily)
      return InvalidCampaign("content.invalid_campaign_definition",
                             "Campaign '" + campaignID.Canonical() + "': " + transitionContext +
                               " targets unsupported family '" + std::string(targetFamily) + "'");
    if (transition.target.expectedFamily.Value() != targetFamily)
      return InvalidCampaign("content.invalid_campaign_definition",
                             "Campaign '" + campaignID.Canonical() + "': " + transitionContext +
                               " target reference family does not match target identity family");
    const auto* transitionTarget = resolved.Find(transition.target.target);
    if (transitionTarget == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition",
                             "Campaign '" + campaignID.Canonical() + "': " + transitionContext + " target '" +
                               transition.target.target.Canonical() + "' is missing or unavailable");
    if (targetFamily == Content::CampaignStageFamily &&
        std::get_if<Content::CampaignStageDefinition>(transitionTarget) == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                      "': " + transitionContext +
                                                                      " target is not an active campaign stage");
    if (targetFamily == Content::CampaignOutcomeFamily &&
        std::get_if<Content::CampaignOutcomeDefinition>(transitionTarget) == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                      "': " + transitionContext +
                                                                      " target is not an active campaign outcome");

    for (const Content::CampaignCondition& condition : transition.conditions)
    {
      const std::string_view expected = FamilyFor(condition.kind);
      const std::string conditionContext = transitionContext + " condition '" + std::string(expected) + "'";
      if (auto status = CheckReferenceFamily(condition.target, expected, conditionContext); !status.IsOk())
      {
        const auto& diagnostics = status.Diagnostics();
        if (diagnostics.empty())
          return status;
        return InvalidCampaign(diagnostics.front().code,
                               "Campaign '" + campaignID.Canonical() + "': " + diagnostics.front().message);
      }
      const auto* conditionTarget = resolved.Find(condition.target.target);
      if (conditionTarget == nullptr)
        return InvalidCampaign("content.invalid_campaign_definition",
                               "Campaign '" + campaignID.Canonical() + "': " + conditionContext + " target '" +
                                 condition.target.target.Canonical() + "' is missing or unavailable");
      if (expected == Content::CampaignCounterFamily &&
          std::get_if<Content::CampaignCounterDefinition>(conditionTarget) == nullptr)
        return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                        "': " + conditionContext +
                                                                        " target is not an active campaign counter");
      if (expected == Content::CampaignFlagFamily)
      {
        if (std::get_if<Content::CampaignFlagDefinition>(conditionTarget) == nullptr)
          return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                          "': " + conditionContext +
                                                                          " target is not an active campaign flag");
        if (condition.value != 0 && condition.value != 1)
          return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                          "': " + conditionContext +
                                                                          " flag comparison value must be 0 or 1");
      }
    }

    for (const Content::CampaignEffect& effect : transition.effects)
    {
      const std::string_view expected = FamilyFor(effect.kind);
      const std::string effectContext = transitionContext + " effect '" + std::string(expected) + "'";
      if (auto status = CheckReferenceFamily(effect.target, expected, effectContext); !status.IsOk())
      {
        const auto& diagnostics = status.Diagnostics();
        if (diagnostics.empty())
          return status;
        return InvalidCampaign(diagnostics.front().code,
                               "Campaign '" + campaignID.Canonical() + "': " + diagnostics.front().message);
      }
      const auto* effectTarget = resolved.Find(effect.target.target);
      if (effectTarget == nullptr)
        return InvalidCampaign("content.invalid_campaign_definition",
                               "Campaign '" + campaignID.Canonical() + "': " + effectContext + " target '" +
                                 effect.target.target.Canonical() + "' is missing or unavailable");
      if (expected == Content::CampaignCounterFamily)
      {
        const auto* counter = std::get_if<Content::CampaignCounterDefinition>(effectTarget);
        if (counter == nullptr)
          return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                          "': " + effectContext +
                                                                          " target is not an active campaign counter");
        if (effect.kind == Content::CampaignEffectKind::CounterSet &&
            (effect.value < counter->minimum || effect.value > counter->maximum))
          return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                          "': " + effectContext +
                                                                          " value is outside the target counter range");
      }
      else
      {
        if (std::get_if<Content::CampaignFlagDefinition>(effectTarget) == nullptr)
          return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                          "': " + effectContext +
                                                                          " target is not an active campaign flag");
        if (effect.value != 0 && effect.value != 1)
          return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() + "': " +
                                                                          effectContext + " flag value must be 0 or 1");
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status ValidateSessionContent(const Content::ResolvedContent& resolved, const Content::ContentID& campaignID,
                                    const Content::CampaignDefinition& campaign,
                                    const Content::CampaignBootstrapDefinition*& bootstrapOut)
{
  auto status =
    Contextualize(Content::ValidateCampaignDefinitionPayload(campaign.label, campaign.description, campaign.profileName,
                                                             campaign.rootPackages, campaign.bootstrap),
                  campaignID);
  if (!status.IsOk())
    return status;
  if (resolved.ProfileName() != campaign.profileName)
    return InvalidCampaign("content.campaign_profile_mismatch",
                           "Campaign '" + campaignID.Canonical() + "' selects profile '" + campaign.profileName +
                             "' but resolved content uses profile '" + resolved.ProfileName() + "'");
  for (const Content::PackageID& root : campaign.rootPackages)
  {
    const auto& packages = resolved.Packages();
    const bool selected =
      std::any_of(packages.begin(), packages.end(),
                  [&root](const Content::ResolvedPackageRecord& record) { return record.id == root; });
    if (!selected)
      return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                      "' root package '" + root.Value() +
                                                                      "' is not selected in resolved content");
  }

  for (const Content::ResolvedDefinition& record : resolved.Definitions())
  {
    if (const auto* counter = std::get_if<Content::CampaignCounterDefinition>(&record.definition))
    {
      status = Contextualize(Content::ValidateCampaignCounterPayload(counter->label, counter->minimum, counter->maximum,
                                                                     counter->initialValue),
                             campaignID);
      if (!status.IsOk())
        return status;
    }
    else if (const auto* flag = std::get_if<Content::CampaignFlagDefinition>(&record.definition))
    {
      status = Contextualize(Content::ValidateCampaignFlagPayload(flag->label), campaignID);
      if (!status.IsOk())
        return status;
    }
    else if (const auto* stage = std::get_if<Content::CampaignStageDefinition>(&record.definition))
    {
      status = Contextualize(
        Content::ValidateCampaignStagePayload(stage->label, stage->description, stage->transitions), campaignID);
      if (!status.IsOk())
        return status;
      status = ValidateStageTransitionTargets(resolved, *stage, campaignID);
      if (!status.IsOk())
        return status;
    }
    else if (const auto* outcome = std::get_if<Content::CampaignOutcomeDefinition>(&record.definition))
    {
      status = Contextualize(Content::ValidateCampaignOutcomePayload(outcome->label, outcome->description), campaignID);
      if (!status.IsOk())
        return status;
    }
  }

  status = CheckReferenceFamily(campaign.bootstrap, Content::CampaignBootstrapFamily,
                                "Campaign '" + campaignID.Canonical() + "' bootstrap reference");
  if (!status.IsOk())
  {
    const auto& diagnostics = status.Diagnostics();
    if (diagnostics.empty())
      return status;
    return InvalidCampaign(diagnostics.front().code,
                           "Campaign '" + campaignID.Canonical() + "': " + diagnostics.front().message);
  }
  const auto* bootstrapDefinition = resolved.Find(campaign.bootstrap.target);
  const auto* bootstrap =
    bootstrapDefinition == nullptr ? nullptr : std::get_if<Content::CampaignBootstrapDefinition>(bootstrapDefinition);
  if (bootstrap == nullptr)
    return InvalidCampaign("content.invalid_campaign_definition",
                           "Campaign '" + campaignID.Canonical() + "' bootstrap '" +
                             campaign.bootstrap.target.Canonical() + "' is missing or not an active bootstrap");
  status = Contextualize(Content::ValidateCampaignBootstrapPayload(bootstrap->label, bootstrap->initialStage,
                                                                   bootstrap->initialCounters, bootstrap->initialFlags,
                                                                   {}, bootstrap->fieldWorld, bootstrap->presentation),
                         campaignID);
  if (!status.IsOk())
    return status;

  if (auto referenceStatus = CheckReferenceFamily(bootstrap->initialStage, Content::CampaignStageFamily,
                                                  "Campaign '" + campaignID.Canonical() + "' bootstrap stage");
      !referenceStatus.IsOk())
  {
    const auto& diagnostics = referenceStatus.Diagnostics();
    if (diagnostics.empty())
      return referenceStatus;
    return InvalidCampaign(diagnostics.front().code,
                           "Campaign '" + campaignID.Canonical() + "': " + diagnostics.front().message);
  }
  const auto* initialStage = resolved.Find(bootstrap->initialStage.target);
  if (initialStage == nullptr || std::get_if<Content::CampaignStageDefinition>(initialStage) == nullptr)
    return InvalidCampaign("content.invalid_campaign_definition",
                           "Campaign '" + campaignID.Canonical() + "' initial stage '" +
                             bootstrap->initialStage.target.Canonical() + "' is missing or not an active stage");

  for (std::size_t index = 0; index < bootstrap->initialCounters.size(); ++index)
  {
    const Content::CampaignCounterInitial& entry = bootstrap->initialCounters[index];
    const std::string entryContext =
      "Campaign '" + campaignID.Canonical() + "' bootstrap initial counter '" + entry.counter.target.Canonical() + "'";
    if (auto entryStatus = CheckReferenceFamily(entry.counter, Content::CampaignCounterFamily, entryContext);
        !entryStatus.IsOk())
    {
      const auto& diagnostics = entryStatus.Diagnostics();
      if (diagnostics.empty())
        return entryStatus;
      return InvalidCampaign(diagnostics.front().code, entryContext + ": " + diagnostics.front().message);
    }
    for (std::size_t previous = 0; previous < index; ++previous)
      if (bootstrap->initialCounters[previous].counter.target == entry.counter.target)
        return InvalidCampaign("content.invalid_campaign_definition", entryContext + " is duplicated");
    const auto* counter = FindCounterDefinition(resolved, entry.counter.target);
    if (counter == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition",
                             entryContext + " is missing or not an active counter");
    if (entry.value < counter->minimum || entry.value > counter->maximum)
      return InvalidCampaign("content.invalid_campaign_definition",
                             entryContext + " value " + std::to_string(entry.value) +
                               " is outside the declared range [" + std::to_string(counter->minimum) + ", " +
                               std::to_string(counter->maximum) + "]");
  }

  for (std::size_t index = 0; index < bootstrap->initialFlags.size(); ++index)
  {
    const Content::CampaignFlagInitial& entry = bootstrap->initialFlags[index];
    const std::string entryContext =
      "Campaign '" + campaignID.Canonical() + "' bootstrap initial flag '" + entry.flag.target.Canonical() + "'";
    if (auto entryStatus = CheckReferenceFamily(entry.flag, Content::CampaignFlagFamily, entryContext);
        !entryStatus.IsOk())
    {
      const auto& diagnostics = entryStatus.Diagnostics();
      if (diagnostics.empty())
        return entryStatus;
      return InvalidCampaign(diagnostics.front().code, entryContext + ": " + diagnostics.front().message);
    }
    for (std::size_t previous = 0; previous < index; ++previous)
      if (bootstrap->initialFlags[previous].flag.target == entry.flag.target)
        return InvalidCampaign("content.invalid_campaign_definition", entryContext + " is duplicated");
    if (FindFlagDefinition(resolved, entry.flag.target) == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition", entryContext + " is missing or not an active flag");
  }

  bootstrapOut = bootstrap;
  return Core::Status::Ok();
}

} // namespace

const char* ToString(CampaignLifecycle lifecycle) noexcept
{
  switch (lifecycle)
  {
    case CampaignLifecycle::Active:
      return "active";
    case CampaignLifecycle::Paused:
      return "paused";
    case CampaignLifecycle::Completed:
      return "completed";
    case CampaignLifecycle::Terminated:
      return "terminated";
  }
  return "active";
}

CampaignSession::CampaignSession(std::shared_ptr<const Content::ResolvedContent> resolvedContent,
                                 Content::ContentID campaignID, std::string contentRevision, std::uint64_t seed,
                                 Content::ContentID currentStage, std::vector<CampaignStateCounter> counters,
                                 std::vector<CampaignStateFlag> flags)
    : content_(std::move(resolvedContent))
    , campaignID_(std::move(campaignID))
    , contentRevision_(std::move(contentRevision))
    , seed_(seed)
    , currentStage_(std::move(currentStage))
    , counters_(std::move(counters))
    , flags_(std::move(flags))
{
}

CampaignSession::~CampaignSession() = default;

Core::Status CampaignSession::Create(std::shared_ptr<const Content::ResolvedContent> resolvedContent,
                                     const Content::ContentID& campaignID, std::uint64_t seed,
                                     std::unique_ptr<CampaignSession>& out, CampaignOptions options)
{
  if (resolvedContent == nullptr)
    return InvalidCampaign("content.missing", "Campaign session requires resolved content");
  if (resolvedContent->Revision().empty())
    return InvalidCampaign("content.empty_revision", "Resolved content has an empty semantic revision");
  if (!campaignID.Valid() || campaignID.Family().Value() != Content::CampaignDefinitionFamily)
    return InvalidCampaign("content.invalid_identity",
                           "Campaign identity '" + campaignID.Canonical() + "' must be a valid 'campaign.definition'");
  const auto* campaignDefinition = resolvedContent->Find(campaignID);
  const auto* campaign =
    campaignDefinition == nullptr ? nullptr : std::get_if<Content::CampaignDefinition>(campaignDefinition);
  if (campaign == nullptr)
    return InvalidCampaign("content.missing_campaign", "Campaign definition '" + campaignID.Canonical() +
                                                         "' is missing, unavailable or not a campaign definition");
  if (campaign->id != campaignID)
    return InvalidCampaign("content.missing_campaign", "Campaign definition identity '" + campaign->id.Canonical() +
                                                         "' does not match requested campaign '" +
                                                         campaignID.Canonical() + "'");

  const Content::CampaignBootstrapDefinition* bootstrap = nullptr;
  if (auto status = ValidateSessionContent(*resolvedContent, campaignID, *campaign, bootstrap); !status.IsOk())
    return status;
  if (bootstrap->fieldWorld.has_value())
  {
    if (auto status = CheckReferenceFamily(*bootstrap->fieldWorld, Content::FieldWorldFamily,
                                           "Campaign '" + campaignID.Canonical() + "' bootstrap field world");
        !status.IsOk())
      return Contextualize(status, campaignID);
    const Content::ContentDefinition* fieldDefinition = resolvedContent->Find(bootstrap->fieldWorld->target);
    const auto* fieldWorld =
      fieldDefinition == nullptr ? nullptr : std::get_if<Content::FieldWorldDefinition>(fieldDefinition);
    if (fieldWorld == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition", "Campaign '" + campaignID.Canonical() +
                                                                      "' bootstrap field world '" +
                                                                      bootstrap->fieldWorld->target.Canonical() +
                                                                      "' is missing, unavailable or not a field world");
    if (auto status = Contextualize(Content::ValidateFieldWorldPayload(*fieldWorld), campaignID); !status.IsOk())
      return status;
  }
  if (bootstrap->presentation.has_value())
  {
    if (auto status = CheckReferenceFamily(*bootstrap->presentation, Content::PresentationShowFamily,
                                           "Campaign '" + campaignID.Canonical() + "' bootstrap presentation");
        !status.IsOk())
      return Contextualize(status, campaignID);
    const Content::ContentDefinition* showDefinition = resolvedContent->Find(bootstrap->presentation->target);
    const auto* show =
      showDefinition == nullptr ? nullptr : std::get_if<Content::PresentationShowDefinition>(showDefinition);
    if (show == nullptr)
      return InvalidCampaign("content.invalid_campaign_definition",
                             "Campaign '" + campaignID.Canonical() + "' bootstrap presentation '" +
                               bootstrap->presentation->target.Canonical() +
                               "' is missing, unavailable or not a presentation show");
    if (auto status = Contextualize(Content::ValidatePresentationShowPayload(*show), campaignID); !status.IsOk())
      return status;
    if (options.presentationProvider == nullptr)
      return InvalidCampaign("presentation.provider_required",
                             "Campaign '" + campaignID.Canonical() +
                               "' binds a presentation show and requires an explicit presentation provider");
  }

  std::vector<CampaignStateCounter> counters;
  std::vector<CampaignStateFlag> flags;
  for (const Content::ResolvedDefinition& record : resolvedContent->Definitions())
    if (const auto* counter = std::get_if<Content::CampaignCounterDefinition>(&record.definition))
      counters.push_back(CampaignStateCounter{counter->id, counter->initialValue});
    else if (const auto* flag = std::get_if<Content::CampaignFlagDefinition>(&record.definition))
      flags.push_back(CampaignStateFlag{flag->id, false});
  for (const Content::CampaignCounterInitial& entry : bootstrap->initialCounters)
  {
    CampaignStateCounter* state = FindCounter(counters, entry.counter.target);
    if (state == nullptr)
      return InvalidState("Campaign '" + campaignID.Canonical() + "' initial counter '" +
                          entry.counter.target.Canonical() + "' has no state entry");
    state->value = entry.value;
  }
  for (const Content::CampaignFlagInitial& entry : bootstrap->initialFlags)
  {
    CampaignStateFlag* state = FindFlag(flags, entry.flag.target);
    if (state == nullptr)
      return InvalidState("Campaign '" + campaignID.Canonical() + "' initial flag '" + entry.flag.target.Canonical() +
                          "' has no state entry");
    state->value = entry.value;
  }

  auto session = std::unique_ptr<CampaignSession>(
    new CampaignSession(resolvedContent, campaignID, resolvedContent->Revision(), seed, bootstrap->initialStage.target,
                        std::move(counters), std::move(flags)));
  if (auto status = session->simulation_.AddRNGStream(std::string(CampaignStream), seed); !status.IsOk())
    return status;
  if (auto status = session->simulation_.ConfigureTrace(Sim::TraceOptions{options.enableTrace, options.maxTraceEvents});
      !status.IsOk())
    return status;
  CampaignSession* const rawSession = session.get();
  if (auto status = session->simulation_.RegisterSystem(Sim::SimulationPhase::Simulate, "campaign-progression",
                                                        [rawSession](Sim::SimulationContext& context)
                                                        { return rawSession->RunProgressionSystem(context); });
      !status.IsOk())
    return status;
  if (bootstrap->fieldWorld.has_value())
  {
    if (auto status = Field::FieldRuntime::Create(*resolvedContent, bootstrap->fieldWorld->target, session->simulation_,
                                                  session->fieldRuntime_);
        !status.IsOk())
      return status;
  }
  session->presentationLimits_ = options.presentationLimits;
  session->presentationProvider_ = options.presentationProvider;
  if (bootstrap->presentation.has_value())
  {
    Presentation::PresentationOptions presentationOptions;
    presentationOptions.locale = options.presentationLocale;
    presentationOptions.limits = options.presentationLimits;
    if (auto status = Presentation::PresentationSession::Create(resolvedContent, bootstrap->presentation->target,
                                                                *options.presentationProvider, presentationOptions,
                                                                session->presentationSession_);
        !status.IsOk())
      return status;
    session->presentationShowID_ = bootstrap->presentation->target;
    session->presentationLocale_ = session->presentationSession_->Locale();
  }
  const bool hasEventDefinitions =
    std::any_of(resolvedContent->Definitions().begin(), resolvedContent->Definitions().end(),
                [](const Content::ResolvedDefinition& record)
                { return std::holds_alternative<Content::EventDefinition>(record.definition); });
  if (hasEventDefinitions)
  {
    Scripting::HostCallbacks callbacks;
    callbacks.context = rawSession;
    callbacks.readCounter = &CampaignSession::ReadCounterCallback;
    callbacks.readFlag = &CampaignSession::ReadFlagCallback;
    callbacks.writeCounter = &CampaignSession::WriteCounterCallback;
    callbacks.writeFlag = &CampaignSession::WriteFlagCallback;
    callbacks.actorInfo = &CampaignSession::ActorInfoCallback;
    callbacks.presentationEmit = &CampaignSession::PresentationEmitCallback;
    if (session->fieldRuntime_ != nullptr)
    {
      callbacks.fieldPlace = &CampaignSession::FieldPlaceCallback;
      callbacks.fieldLeader = &CampaignSession::FieldLeaderCallback;
      callbacks.fieldObjectSolid = &CampaignSession::FieldObjectSolidCallback;
      callbacks.fieldObjectPresent = &CampaignSession::FieldObjectPresentCallback;
      callbacks.fieldActorPresent = &CampaignSession::FieldActorPresentCallback;
      callbacks.fieldSetObjectSolid = &CampaignSession::FieldSetObjectSolidCallback;
    }
    if (auto status = Scripting::EventRuntime::Create(*resolvedContent, session->simulation_, options.scriptSources,
                                                      options.scriptGrants, options.executionLimits, callbacks,
                                                      session->eventRuntime_);
        !status.IsOk())
      return status;
  }
  if (auto status = session->simulation_.Initialize(resolvedContent, 0); !status.IsOk())
    return status;
  if (session->fieldRuntime_ != nullptr)
    if (auto status = session->fieldRuntime_->PopulateInitialScene(); !status.IsOk())
      return status;
  if (auto status = session->RefreshPresentation(); !status.IsOk())
    return status;
  out = std::move(session);
  return Core::Status::Ok();
}

CampaignLifecycle CampaignSession::Lifecycle() const noexcept
{
  return lifecycle_;
}

const Content::ContentID& CampaignSession::CampaignID() const noexcept
{
  return campaignID_;
}

const Content::ResolvedContent* CampaignSession::ResolvedContent() const noexcept
{
  return content_.get();
}

const std::string& CampaignSession::ContentRevision() const noexcept
{
  return contentRevision_;
}

std::uint64_t CampaignSession::Seed() const noexcept
{
  return seed_;
}

const Content::ContentID& CampaignSession::CurrentStage() const noexcept
{
  return currentStage_;
}

const std::optional<Content::ContentID>& CampaignSession::Outcome() const noexcept
{
  return outcome_;
}

std::optional<bool> CampaignSession::OutcomeSuccess() const noexcept
{
  return outcomeSuccess_;
}

std::uint64_t CampaignSession::TransitionCount() const noexcept
{
  return transitionCount_;
}

Core::Status CampaignSession::Counter(const Content::ContentID& id, std::int64_t& out) const
{
  const CampaignStateCounter* state = FindCounter(counters_, id);
  if (state == nullptr)
    return InvalidCampaign("campaign.unknown_counter",
                           "Campaign '" + campaignID_.Canonical() + "' has no counter '" + id.Canonical() + "'");
  out = state->value;
  return Core::Status::Ok();
}

Core::Status CampaignSession::Flag(const Content::ContentID& id, bool& out) const
{
  const CampaignStateFlag* state = FindFlag(flags_, id);
  if (state == nullptr)
    return InvalidCampaign("campaign.unknown_flag",
                           "Campaign '" + campaignID_.Canonical() + "' has no flag '" + id.Canonical() + "'");
  out = state->value;
  return Core::Status::Ok();
}

const std::vector<CampaignStateCounter>& CampaignSession::Counters() const noexcept
{
  return counters_;
}

const std::vector<CampaignStateFlag>& CampaignSession::Flags() const noexcept
{
  return flags_;
}

Core::Status CampaignSession::CreateActor(std::uint64_t tag, std::int64_t value, Sim::EntityID& out)
{
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  Sim::EntityID actor;
  if (auto status = simulation_.CreateEntity(actor); !status.IsOk())
    return status;
  if (auto status = simulation_.SetEntityPayload(actor, Sim::EntityPayload{tag, value}); !status.IsOk())
  {
    (void)simulation_.DestroyEntity(actor);
    return status;
  }
  out = actor;
  return Core::Status::Ok();
}

Core::Status CampaignSession::DestroyActor(Sim::EntityID actor)
{
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  if (auto status = simulation_.DestroyEntity(actor); !status.IsOk())
    return status;
  if (eventRuntime_ != nullptr)
    (void)eventRuntime_->InvalidateActor(actor);
  return Core::Status::Ok();
}

Core::Status CampaignSession::SubmitEvent(std::string_view trigger, std::optional<Sim::EntityID> actor,
                                          Scripting::ContextID* out)
{
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  if (eventRuntime_ == nullptr)
    return Refused("campaign.event_runtime_unavailable",
                   "Campaign '" + campaignID_.Canonical() + "' has no active event definitions");
  Scripting::ContextID id = 0;
  if (auto status = eventRuntime_->Submit(trigger, actor, id); !status.IsOk())
    return status;
  if (out != nullptr)
    *out = id;
  return Core::Status::Ok();
}

const Field::FieldRuntime* CampaignSession::FieldRuntime() const noexcept
{
  return fieldRuntime_.get();
}

Core::Status CampaignSession::FieldCommandRefusal() const
{
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  if (auto status = BattleHandoverRefusal(); !status.IsOk())
    return status;
  if (fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + campaignID_.Canonical() + "' has no active field world");
  return Core::Status::Ok();
}

Core::Status CampaignSession::BattleHandoverRefusal() const
{
  if (activeHandover_.has_value())
    return Refused("campaign.battle_active", "Campaign '" + campaignID_.Canonical() +
                                               "' has an active battle handover '" + activeHandover_->token + "'");
  return Core::Status::Ok();
}

Core::Status CampaignSession::BeginBattleHandover(const Content::ContentID& provider,
                                                  const Content::ContentID& encounter, std::uint64_t seed,
                                                  Battle::FieldBattleHandover& out)
{
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  if (activeHandover_.has_value())
    return Refused("campaign.battle_active",
                   "Campaign '" + campaignID_.Canonical() + "' already has an active battle handover");
  if (fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + campaignID_.Canonical() + "' has no active field world");
  const Content::ContentDefinition* definition = content_->Find(provider);
  const auto* profile = definition == nullptr ? nullptr : std::get_if<Content::BattleProfileDefinition>(definition);
  if (profile == nullptr)
    return Refused("campaign.battle_provider_missing", "Battle provider '" + provider.Canonical() + "' is unavailable");
  bool encounterFound = false;
  for (const auto& entry : profile->encounters)
    encounterFound = encounterFound || entry.id == encounter;
  if (!encounterFound)
    return Refused("campaign.battle_encounter_missing", "Encounter '" + encounter.Canonical() +
                                                          "' is not declared by provider '" + provider.Canonical() +
                                                          "'");
  Field::FieldSnapshot fieldSnapshot;
  if (auto status = fieldRuntime_->CaptureSnapshot(fieldSnapshot); !status.IsOk())
    return status;
  Battle::FieldBattleHandover handover;
  handover.token = "handover:" + provider.Canonical() + ":" + encounter.Canonical() + ":" + std::to_string(seed);
  handover.provider = provider;
  handover.encounter = encounter;
  handover.seed = seed;
  handover.suspendedFieldActors = fieldSnapshot.actors.size() + 1u;
  handover.fieldCommandPending = fieldRuntime_->CommandPending();
  handover.fieldInteractionPending = lastFieldInteraction_.accepted;
  activeHandover_ = handover;
  out = handover;
  return Core::Status::Ok();
}

Core::Status CampaignSession::CancelBattleHandover()
{
  if (!activeHandover_.has_value())
    return Refused("campaign.no_battle_handover",
                   "Campaign '" + campaignID_.Canonical() + "' has no active battle handover");
  activeHandover_.reset();
  return Core::Status::Ok();
}

Core::Status CampaignSession::ApplyBattleOutcome(const Battle::BattleOutcome& outcome)
{
  if (lifecycle_ != CampaignLifecycle::Active)
    return Refused("campaign.not_active",
                   "Campaign '" + campaignID_.Canonical() + "' must be active to apply a battle outcome");
  for (const std::string& token : battleState_.appliedOutcomes)
    if (token == outcome.battleToken)
      return Refused("campaign.battle_outcome_applied",
                     "Battle outcome token '" + outcome.battleToken + "' was already applied");
  Battle::BattleCampaignState candidate = battleState_;
  if (auto status = Battle::ApplyBattleOutcome(*content_, outcome, candidate); !status.IsOk())
    return status;
  std::vector<CampaignStateCounter> nextCounters = counters_;
  for (const auto& reward : outcome.rewards)
  {
    const Content::ContentDefinition* definition = content_->Find(reward.counter.target);
    const auto* counterDef =
      definition == nullptr ? nullptr : std::get_if<Content::CampaignCounterDefinition>(definition);
    if (counterDef == nullptr)
      return InvalidState("Campaign '" + campaignID_.Canonical() + "' reward references missing counter '" +
                          reward.counter.target.Canonical() + "'");
    CampaignStateCounter* state = FindCounter(nextCounters, reward.counter.target);
    if (state == nullptr)
      return InvalidState("Campaign '" + campaignID_.Canonical() + "' has no state for counter '" +
                          reward.counter.target.Canonical() + "'");
    std::int64_t sum = 0;
    if (!Core::CheckedAddI64(state->value, reward.amount, sum))
      return InvalidCampaign("campaign.counter_overflow", "Campaign '" + campaignID_.Canonical() + "' counter '" +
                                                            reward.counter.target.Canonical() + "' overflows");
    if (sum < counterDef->minimum || sum > counterDef->maximum)
      return InvalidCampaign("campaign.counter_out_of_range", "Campaign '" + campaignID_.Canonical() + "' counter '" +
                                                                reward.counter.target.Canonical() +
                                                                "' is outside declared range");
    state->value = sum;
  }
  std::vector<CampaignStateFlag> nextFlags = flags_;
  for (const auto& consequence : outcome.consequences)
  {
    const Content::ContentDefinition* definition = content_->Find(consequence.flag.target);
    const auto* flagDef = definition == nullptr ? nullptr : std::get_if<Content::CampaignFlagDefinition>(definition);
    if (flagDef == nullptr)
      return InvalidState("Campaign '" + campaignID_.Canonical() + "' consequence references missing flag '" +
                          consequence.flag.target.Canonical() + "'");
    CampaignStateFlag* state = FindFlag(nextFlags, consequence.flag.target);
    if (state == nullptr)
      return InvalidState("Campaign '" + campaignID_.Canonical() + "' has no state for flag '" +
                          consequence.flag.target.Canonical() + "'");
    state->value = consequence.value;
  }
  counters_ = std::move(nextCounters);
  flags_ = std::move(nextFlags);
  battleState_ = std::move(candidate);
  return Core::Status::Ok();
}

Core::Status CampaignSession::FinishBattleHandover(const Battle::BattleOutcome& outcome)
{
  if (!activeHandover_.has_value())
    return Refused("campaign.no_battle_handover",
                   "Campaign '" + campaignID_.Canonical() + "' has no active battle handover");
  if (auto status = ApplyBattleOutcome(outcome); !status.IsOk())
    return status;
  activeHandover_.reset();
  return RefreshPresentation();
}

bool CampaignSession::BattleHandoverActive() const noexcept
{
  return activeHandover_.has_value();
}

const std::optional<Battle::FieldBattleHandover>& CampaignSession::BattleHandover() const noexcept
{
  return activeHandover_;
}

const Battle::BattleCampaignState& CampaignSession::BattleCampaignState() const noexcept
{
  return battleState_;
}

Core::Status CampaignSession::EvaluateBattlePresentation(const Battle::BattleObservation& observation,
                                                         std::uint64_t logicalTick, std::string sceneKey,
                                                         Presentation::PresentationFrame* out)
{
  if (presentationSession_ == nullptr)
    return Refused("campaign.presentation_unavailable",
                   "Campaign '" + campaignID_.Canonical() + "' has no active presentation session");
  Presentation::PresentationFrame frame;
  auto status = presentationSession_->Evaluate(
    MapBattlePresentationObservation(observation, logicalTick, std::move(sceneKey)), logicalTick, frame);
  if (!status.IsOk())
    return status;
  if (out != nullptr)
    *out = std::move(frame);
  return Core::Status::Ok();
}

Core::Status CampaignSession::PrepareFieldMove(Content::FieldDirection direction)
{
  if (auto status = FieldCommandRefusal(); !status.IsOk())
    return status;
  return fieldRuntime_->PrepareMove(direction);
}

Core::Status CampaignSession::PrepareFieldHandover(const Field::FieldPlaceID& destination, std::int32_t x,
                                                   std::int32_t y)
{
  if (auto status = FieldCommandRefusal(); !status.IsOk())
    return status;
  return fieldRuntime_->PrepareHandover(destination, x, y);
}

Core::Status CampaignSession::PrepareFieldLeaveActor(const Field::FieldActorID& actor)
{
  if (auto status = FieldCommandRefusal(); !status.IsOk())
    return status;
  return fieldRuntime_->PrepareLeaveActor(actor);
}

Core::Status CampaignSession::PrepareFieldLeaveObject(const Field::FieldObjectID& object)
{
  if (auto status = FieldCommandRefusal(); !status.IsOk())
    return status;
  return fieldRuntime_->PrepareLeaveObject(object);
}

Core::Status CampaignSession::SubmitFieldInteraction(bool actorTarget, std::string_view name,
                                                     const Content::ContentID& eventID, Sim::EntityID target)
{
  if (eventRuntime_ == nullptr)
    return Refused("campaign.event_runtime_unavailable",
                   "Campaign '" + campaignID_.Canonical() + "' has no active event definitions");
  if (fieldRuntime_->CommandPending())
    return Refused("field.command_pending", "A field command is already pending for the next tick");
  const Content::ContentDefinition* eventDefinition = content_->Find(eventID);
  const auto* event = eventDefinition == nullptr ? nullptr : std::get_if<Content::EventDefinition>(eventDefinition);
  if (event == nullptr)
    return InvalidState("Campaign '" + campaignID_.Canonical() + "' interaction event '" + eventID.Canonical() +
                        "' is unavailable");
  Scripting::ContextID context = 0;
  if (auto status = eventRuntime_->Submit(event->trigger, target, context); !status.IsOk())
    return status;
  lastFieldInteraction_ = Field::FieldInteractionOutcome{true, "accepted", context};
  fieldRuntime_->SetPendingInteractionObservation(actorTarget ? "actor" : "object", name, context);
  if (auto status = simulation_.AdvanceTick(); !status.IsOk())
  {
    fieldRuntime_->ClearPendingInteractionObservation();
    return status;
  }
  return Core::Status::Ok();
}

Core::Status CampaignSession::FieldInteractActor(const Field::FieldActorID& actor)
{
  if (auto status = FieldCommandRefusal(); !status.IsOk())
    return status;
  Content::ContentID eventID;
  Sim::EntityID target;
  if (auto status = fieldRuntime_->ActorInteraction(actor, eventID, target); !status.IsOk())
    return status;
  return SubmitFieldInteraction(true, actor.Value(), eventID, target);
}

Core::Status CampaignSession::FieldInteractObject(const Field::FieldObjectID& object)
{
  if (auto status = FieldCommandRefusal(); !status.IsOk())
    return status;
  Content::ContentID eventID;
  Sim::EntityID target;
  if (auto status = fieldRuntime_->ObjectInteraction(object, eventID, target); !status.IsOk())
    return status;
  return SubmitFieldInteraction(false, object.Value(), eventID, target);
}

const Field::FieldInteractionOutcome& CampaignSession::LastFieldInteractionOutcome() const noexcept
{
  return lastFieldInteraction_;
}

Core::Status CampaignSession::Advance()
{
  if (auto status = BattleHandoverRefusal(); !status.IsOk())
    return status;
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  if (auto status = simulation_.AdvanceTick(); !status.IsOk())
    return status;
  return RefreshPresentation();
}

std::vector<Scripting::EventContextInfo> CampaignSession::EventContexts() const
{
  if (eventRuntime_ == nullptr)
    return {};
  return eventRuntime_->Contexts();
}

std::optional<Scripting::EventContextInfo> CampaignSession::EventContext(Scripting::ContextID id) const
{
  if (eventRuntime_ == nullptr)
    return std::nullopt;
  return eventRuntime_->Context(id);
}

Core::Status CampaignSession::CancelEvent(Scripting::ContextID id)
{
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed");
  if (eventRuntime_ == nullptr)
    return Refused("campaign.event_runtime_unavailable",
                   "Campaign '" + campaignID_.Canonical() + "' has no active event definitions");
  return eventRuntime_->Cancel(id);
}

const Scripting::EventRuntime* CampaignSession::EventRuntime() const noexcept
{
  return eventRuntime_.get();
}

const Presentation::PresentationSession* CampaignSession::PresentationSession() const noexcept
{
  return presentationSession_.get();
}

const std::optional<Presentation::PresentationFrame>& CampaignSession::LastPresentationFrame() const noexcept
{
  return lastPresentationFrame_;
}

Core::Status CampaignSession::Pause()
{
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.already_paused", "Campaign '" + campaignID_.Canonical() + "' is already paused");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed and cannot pause");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated and cannot pause");
  if (auto status = simulation_.Pause(); !status.IsOk())
    return status;
  lifecycle_ = CampaignLifecycle::Paused;
  return Core::Status::Ok();
}

Core::Status CampaignSession::Resume()
{
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed and cannot resume");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is terminated and cannot resume");
  if (lifecycle_ != CampaignLifecycle::Paused)
    return Refused("campaign.not_paused", "Campaign '" + campaignID_.Canonical() + "' is not paused");
  if (auto status = simulation_.Resume(); !status.IsOk())
    return status;
  lifecycle_ = CampaignLifecycle::Active;
  return Core::Status::Ok();
}

Core::Status CampaignSession::Terminate()
{
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed",
                   "Campaign '" + campaignID_.Canonical() + "' is completed and cannot terminate");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() + "' is already terminated");
  if (presentationSession_ != nullptr)
    if (auto status = presentationSession_->Retire(); !status.IsOk())
      return status;
  if (auto status = simulation_.Shutdown(); !status.IsOk())
    return status;
  if (eventRuntime_ != nullptr)
    (void)eventRuntime_->InvalidateAll("session.terminated", "Campaign session terminated");
  pending_.reset();
  lifecycle_ = CampaignLifecycle::Terminated;
  return Core::Status::Ok();
}

Core::Status CampaignSession::SubmitInput(std::string_view input)
{
  if (auto status = BattleHandoverRefusal(); !status.IsOk())
    return status;
  if (lifecycle_ == CampaignLifecycle::Paused)
    return Refused("campaign.paused", "Campaign '" + campaignID_.Canonical() + "' is paused and refuses input '" +
                                        std::string(input) + "'");
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed", "Campaign '" + campaignID_.Canonical() + "' is completed and refuses input '" +
                                           std::string(input) + "'");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated", "Campaign '" + campaignID_.Canonical() +
                                            "' is terminated and refuses input '" + std::string(input) + "'");
  if (auto status = Content::ValidateCampaignInput(input); !status.IsOk())
    return status;

  const auto* stageDefinition = content_->Find(currentStage_);
  const auto* stage =
    stageDefinition == nullptr ? nullptr : std::get_if<Content::CampaignStageDefinition>(stageDefinition);
  if (stage == nullptr)
    return InvalidState("Campaign '" + campaignID_.Canonical() + "' current stage '" + currentStage_.Canonical() +
                        "' is missing or not an active stage");

  const Content::CampaignTransition* transition = nullptr;
  for (const Content::CampaignTransition& candidate : stage->transitions)
  {
    if (candidate.input == input)
    {
      transition = &candidate;
      break;
    }
  }
  if (transition == nullptr)
    return Refused("campaign.unknown_input", "Campaign '" + campaignID_.Canonical() + "' stage '" +
                                               currentStage_.Canonical() + "' has no transition for input '" +
                                               std::string(input) + "'");

  for (const Content::CampaignCondition& condition : transition->conditions)
  {
    if (condition.kind == Content::CampaignConditionKind::FlagEquals)
    {
      const CampaignStateFlag* state = FindFlag(flags_, condition.target.target);
      if (state == nullptr)
        return InvalidState("Campaign '" + campaignID_.Canonical() + "' condition references missing flag state '" +
                            condition.target.target.Canonical() + "'");
      if (condition.value != 0 && condition.value != 1)
        return InvalidState("Campaign '" + campaignID_.Canonical() + "' condition has invalid flag value");
      const bool expected = condition.value == 1;
      if (state->value != expected)
        return Refused("campaign.condition_unmet",
                       "Campaign '" + campaignID_.Canonical() + "' stage '" + currentStage_.Canonical() + "' input '" +
                         std::string(input) + "' requires flag '" + condition.target.target.Canonical() + "' to be " +
                         (expected ? "1" : "0") + " but it is " + (state->value ? "1" : "0"));
      continue;
    }
    const CampaignStateCounter* state = FindCounter(counters_, condition.target.target);
    if (state == nullptr)
      return InvalidState("Campaign '" + campaignID_.Canonical() + "' condition references missing counter state '" +
                          condition.target.target.Canonical() + "'");
    bool holds = false;
    switch (condition.kind)
    {
      case Content::CampaignConditionKind::CounterAtLeast:
        holds = state->value >= condition.value;
        break;
      case Content::CampaignConditionKind::CounterAtMost:
        holds = state->value <= condition.value;
        break;
      case Content::CampaignConditionKind::CounterEquals:
        holds = state->value == condition.value;
        break;
      case Content::CampaignConditionKind::FlagEquals:
        break;
    }
    if (!holds)
      return Refused("campaign.condition_unmet",
                     "Campaign '" + campaignID_.Canonical() + "' stage '" + currentStage_.Canonical() + "' input '" +
                       std::string(input) + "' requires counter '" + condition.target.target.Canonical() + "' " +
                       Content::ToString(condition.kind) + " " + std::to_string(condition.value) + " but it is " +
                       std::to_string(state->value));
  }

  std::vector<CampaignStateCounter> nextCounters = counters_;
  std::vector<CampaignStateFlag> nextFlags = flags_;
  for (const Content::CampaignEffect& effect : transition->effects)
  {
    if (effect.kind == Content::CampaignEffectKind::FlagSet)
    {
      CampaignStateFlag* state = FindFlag(nextFlags, effect.target.target);
      if (state == nullptr || FindFlagDefinition(*content_, effect.target.target) == nullptr)
        return InvalidState("Campaign '" + campaignID_.Canonical() + "' effect references missing flag '" +
                            effect.target.target.Canonical() + "'");
      if (effect.value != 0 && effect.value != 1)
        return InvalidState("Campaign '" + campaignID_.Canonical() + "' effect has invalid flag value");
      state->value = effect.value == 1;
      continue;
    }
    CampaignStateCounter* state = FindCounter(nextCounters, effect.target.target);
    const auto* definition = FindCounterDefinition(*content_, effect.target.target);
    if (state == nullptr || definition == nullptr)
      return InvalidState("Campaign '" + campaignID_.Canonical() + "' effect references missing counter '" +
                          effect.target.target.Canonical() + "'");
    std::int64_t nextValue = effect.value;
    if (effect.kind == Content::CampaignEffectKind::CounterAdd)
    {
      if (!Core::CheckedAddI64(state->value, effect.value, nextValue))
        return InvalidCampaign("campaign.counter_out_of_range",
                               "Campaign '" + campaignID_.Canonical() + "' counter '" +
                                 effect.target.target.Canonical() + "' arithmetic overflow adding " +
                                 std::to_string(effect.value) + " to " + std::to_string(state->value));
    }
    if (nextValue < definition->minimum || nextValue > definition->maximum)
      return InvalidCampaign("campaign.counter_out_of_range",
                             "Campaign '" + campaignID_.Canonical() + "' counter '" + effect.target.target.Canonical() +
                               "' value " + std::to_string(nextValue) + " is outside declared range [" +
                               std::to_string(definition->minimum) + ", " + std::to_string(definition->maximum) + "]");
    state->value = nextValue;
  }

  const Content::ContentID targetID = transition->target.target;
  const auto* targetDefinition = content_->Find(targetID);
  if (targetDefinition == nullptr)
    return InvalidState("Campaign '" + campaignID_.Canonical() + "' transition target '" + targetID.Canonical() +
                        "' is missing or unavailable");
  bool targetIsOutcome = false;
  bool outcomeSuccess = false;
  if (std::get_if<Content::CampaignStageDefinition>(targetDefinition) != nullptr)
  {
    targetIsOutcome = false;
  }
  else if (const auto* targetOutcome = std::get_if<Content::CampaignOutcomeDefinition>(targetDefinition))
  {
    targetIsOutcome = true;
    outcomeSuccess = targetOutcome->success;
  }
  else
  {
    return InvalidState("Campaign '" + campaignID_.Canonical() + "' transition target '" + targetID.Canonical() +
                        "' is neither a stage nor an outcome");
  }

  PendingTransition plan;
  plan.target = targetID;
  plan.targetIsOutcome = targetIsOutcome;
  plan.outcomeSuccess = outcomeSuccess;
  plan.nextCounters = std::move(nextCounters);
  plan.nextFlags = std::move(nextFlags);
  if (simulation_.GetTraceOptions().enabled)
    plan.traceInput.assign(input);
  pending_ = std::move(plan);

  auto status = simulation_.AdvanceTick();
  pending_.reset();
  if (!status.IsOk())
    return status;
  if (outcome_.has_value() && lifecycle_ == CampaignLifecycle::Active)
  {
    lifecycle_ = CampaignLifecycle::Completed;
    if (eventRuntime_ != nullptr)
      (void)eventRuntime_->InvalidateAll("session.completed", "Campaign session completed");
  }
  return RefreshPresentation();
}

Core::Status CampaignSession::CapturePersistentState(CampaignPersistentState& out) const
{
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated",
                   "Campaign '" + campaignID_.Canonical() + "' is terminated and cannot be saved");
  if (auto status = BattleHandoverRefusal(); !status.IsOk())
    return status;
  if (pending_.has_value())
    return Refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaignID_.Canonical() + "' has a transition tick in progress");
  if (fieldRuntime_ != nullptr &&
      (fieldRuntime_->CommandPending() || fieldRuntime_->HasPendingInteractionObservation()))
    return Refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaignID_.Canonical() + "' has a pending field command or observation");
  if (!pendingPresentationSignals_.empty())
    return Refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaignID_.Canonical() + "' has unconsumed presentation signals");
  CampaignPersistentState state;
  state.campaignID = campaignID_;
  state.contentRevision = contentRevision_;
  state.lifecycle = lifecycle_;
  state.currentStage = currentStage_;
  state.outcome = outcome_;
  state.outcomeSuccess = outcomeSuccess_;
  state.counters = counters_;
  state.flags = flags_;
  state.transitionCount = transitionCount_;
  state.seed = seed_;
  if (auto status = simulation_.Snapshot(state.simulation); !status.IsOk())
    return status;
  if (fieldRuntime_ != nullptr)
  {
    Field::FieldSnapshot fieldSnapshot;
    if (auto status = fieldRuntime_->CaptureSnapshot(fieldSnapshot); !status.IsOk())
      return status;
    state.field = std::move(fieldSnapshot);
    state.fieldWorld = fieldRuntime_->WorldID();
  }
  state.battle = battleState_;
  state.hasEventRuntime = eventRuntime_ != nullptr;
  if (eventRuntime_ != nullptr)
  {
    if (auto status = eventRuntime_->CaptureSnapshot(state.eventRuntime); !status.IsOk())
    {
      const Core::Diagnostic& diagnostic = status.Diagnostics().front();
      return Refused("campaign.execution_state_unsupported",
                     "Campaign '" + campaignID_.Canonical() +
                       "' has active event execution state: " + diagnostic.message);
    }
  }
  if (presentationSession_ != nullptr)
  {
    state.presentationShow = presentationShowID_;
    state.presentationLocale = presentationLocale_;
    state.presentationFocus = presentationFocus_;
  }
  state.lastFieldInteraction = lastFieldInteraction_;
  out = std::move(state);
  return Core::Status::Ok();
}

Core::Status CampaignSession::ValidatePersistentState(const CampaignPersistentState& state) const
{
  const auto invalid = [&](std::string message)
  {
    return InvalidCampaign("campaign.invalid_persistent_state",
                           "Campaign '" + campaignID_.Canonical() + "' persistent state: " + std::move(message));
  };
  if (state.campaignID != campaignID_)
    return invalid("campaign identity does not match session");
  if (state.contentRevision != contentRevision_ || state.simulation.contentRevision != contentRevision_)
    return invalid("content revision does not match session content revision '" + contentRevision_ + "'");
  if (state.lifecycle != CampaignLifecycle::Active && state.lifecycle != CampaignLifecycle::Paused &&
      state.lifecycle != CampaignLifecycle::Completed)
    return invalid("lifecycle must be active, paused or completed");
  const auto* stageDefinition = content_->Find(state.currentStage);
  if (stageDefinition == nullptr || std::get_if<Content::CampaignStageDefinition>(stageDefinition) == nullptr)
    return invalid("current stage '" + state.currentStage.Canonical() + "' is not an active campaign stage");
  if (state.lifecycle == CampaignLifecycle::Completed)
  {
    if (!state.outcome.has_value() || !state.outcomeSuccess.has_value())
      return invalid("completed lifecycle requires outcome and success flag");
    const auto* outcomeDefinition = content_->Find(*state.outcome);
    const auto* outcome =
      outcomeDefinition == nullptr ? nullptr : std::get_if<Content::CampaignOutcomeDefinition>(outcomeDefinition);
    if (outcome == nullptr || outcome->success != *state.outcomeSuccess)
      return invalid("outcome identity or success flag is inconsistent with resolved content");
  }
  else if (state.outcome.has_value() || state.outcomeSuccess.has_value())
  {
    return invalid("active or paused lifecycle must not carry a terminal outcome");
  }
  if (state.counters.size() != counters_.size() || state.flags.size() != flags_.size())
    return invalid("counter or flag collections do not match active definitions");
  for (std::size_t index = 0; index < state.counters.size(); ++index)
  {
    if (state.counters[index].id != counters_[index].id)
      return invalid("counter identities or order do not match active definitions");
    const auto* definition = FindCounterDefinition(*content_, state.counters[index].id);
    if (definition == nullptr || state.counters[index].value < definition->minimum ||
        state.counters[index].value > definition->maximum)
      return invalid("counter '" + state.counters[index].id.Canonical() + "' is outside declared bounds");
  }
  for (std::size_t index = 0; index < state.flags.size(); ++index)
    if (state.flags[index].id != flags_[index].id)
      return invalid("flag identities or order do not match active definitions");
  const bool paused = state.lifecycle == CampaignLifecycle::Paused;
  if (state.simulation.paused != paused)
    return invalid("simulation pause flag does not match lifecycle");
  if (fieldRuntime_ == nullptr)
  {
    if (state.field.has_value() || state.fieldWorld.has_value())
      return invalid("field state is present but the session has no field world");
    if (state.transitionCount > state.simulation.completedTicks)
      return invalid("transition count exceeds simulation ticks");
  }
  else
  {
    if (!state.field.has_value() || !state.fieldWorld.has_value())
      return invalid("field world state is missing");
    if (*state.fieldWorld != fieldRuntime_->WorldID())
      return invalid("field world identity does not match active field world");
    if (state.transitionCount > state.simulation.completedTicks)
      return invalid("transition count exceeds simulation ticks");
    if (auto status = fieldRuntime_->ValidateSnapshot(*state.field); !status.IsOk())
      return status;
    if (auto status = fieldRuntime_->ValidateStoreSnapshot(*state.field, state.simulation.entities); !status.IsOk())
      return status;
  }
  if (state.seed != seed_)
    return invalid("seed does not match session construction seed");
  if (Core::Status status = Battle::ValidateBattleCampaignState(*content_, state.battle); !status.IsOk())
    return invalid(status.Diagnostics().front().message);
  if (eventRuntime_ == nullptr)
  {
    if (state.hasEventRuntime || !state.eventRuntime.contexts.empty() || state.eventRuntime.nextContextID != 1u)
      return invalid("event execution history is present but the session has no event runtime");
  }
  else
  {
    if (!state.hasEventRuntime)
      return invalid("event execution history is missing for an active event runtime");
    if (auto status = eventRuntime_->ValidateSnapshot(state.eventRuntime, state.simulation.entities.records.size());
        !status.IsOk())
      return status;
  }
  if (state.lastFieldInteraction.accepted && state.lastFieldInteraction.context == 0u)
    return invalid("accepted field interaction has an invalid context identity");
  if (presentationSession_ == nullptr)
  {
    if (state.presentationShow.has_value() || !state.presentationLocale.empty() || !state.presentationFocus.empty())
      return invalid("presentation state is present but the session has no presentation show");
  }
  else
  {
    if (!state.presentationShow.has_value() || *state.presentationShow != presentationShowID_)
      return invalid("presentation show identity does not match session show");
    if (presentationProvider_ == nullptr)
      return Refused("presentation.provider_required", "Presentation reconstruction requires a provider");
    Presentation::PresentationOptions options;
    options.locale = state.presentationLocale;
    options.limits = presentationLimits_;
    std::unique_ptr<Presentation::PresentationSession> candidate;
    if (auto status = Presentation::PresentationSession::Create(content_, presentationShowID_, *presentationProvider_,
                                                                options, candidate);
        !status.IsOk())
      return status;
    if (state.presentationFocus.size() > 256u ||
        std::any_of(state.presentationFocus.begin(), state.presentationFocus.end(),
                    [](char character)
                    {
                      const unsigned char value = static_cast<unsigned char>(character);
                      return value < 0x20u || value == 0x7Fu;
                    }))
      return invalid("presentation focus descriptor is oversized or contains control bytes");
  }
  return Core::Status::Ok();
}

Core::Status CampaignSession::RestorePersistentState(const CampaignPersistentState& state)
{
  if (auto status = ValidatePersistentState(state); !status.IsOk())
    return status;
  std::unique_ptr<Presentation::PresentationSession> restoredPresentation;
  if (presentationSession_ != nullptr)
  {
    Presentation::PresentationOptions options;
    options.locale = state.presentationLocale;
    options.limits = presentationLimits_;
    if (auto status = Presentation::PresentationSession::Create(content_, presentationShowID_, *presentationProvider_,
                                                                options, restoredPresentation);
        !status.IsOk())
      return status;
  }
  if (auto status = simulation_.Restore(state.simulation); !status.IsOk())
    return status;
  if (fieldRuntime_ != nullptr)
  {
    if (auto status = fieldRuntime_->RestoreSnapshot(*state.field); !status.IsOk())
      return status;
  }
  if (eventRuntime_ != nullptr)
  {
    if (auto status = eventRuntime_->RestoreSnapshot(state.eventRuntime, state.simulation.entities.records.size());
        !status.IsOk())
      return status;
  }
  lifecycle_ = state.lifecycle;
  currentStage_ = state.currentStage;
  outcome_ = state.outcome;
  outcomeSuccess_ = state.outcomeSuccess;
  counters_ = state.counters;
  flags_ = state.flags;
  transitionCount_ = state.transitionCount;
  battleState_ = state.battle;
  lastFieldInteraction_ = state.lastFieldInteraction;
  pending_.reset();
  activeHandover_.reset();
  pendingPresentationSignals_.clear();
  presentationFocus_ = state.presentationFocus;
  if (presentationSession_ != nullptr)
  {
    presentationSession_ = std::move(restoredPresentation);
    presentationLocale_ = presentationSession_->Locale();
  }
  else
  {
    presentationFocus_.clear();
    presentationLocale_.clear();
  }
  return RefreshPresentation();
}

Core::Status CampaignSession::Snapshot(CampaignSessionSnapshot& out) const
{
  if (auto status = BattleHandoverRefusal(); !status.IsOk())
    return status;
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated",
                   "Campaign '" + campaignID_.Canonical() + "' is terminated and cannot be snapshotted");
  if (eventRuntime_ != nullptr || presentationSession_ != nullptr)
    return Refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaignID_.Canonical() +
                     "' owns execution or presentation state that is not snapshotted");
  CampaignSessionSnapshot snapshot;
  snapshot.campaignID = campaignID_;
  snapshot.contentRevision = contentRevision_;
  snapshot.lifecycle = lifecycle_;
  snapshot.currentStage = currentStage_;
  snapshot.outcome = outcome_;
  snapshot.counters = counters_;
  snapshot.flags = flags_;
  snapshot.transitionCount = transitionCount_;
  if (auto status = simulation_.Snapshot(snapshot.simulation); !status.IsOk())
    return status;
  if (fieldRuntime_ != nullptr)
  {
    Field::FieldSnapshot fieldSnapshot;
    if (auto status = fieldRuntime_->CaptureSnapshot(fieldSnapshot); !status.IsOk())
      return status;
    snapshot.field = std::move(fieldSnapshot);
  }
  out = std::move(snapshot);
  return Core::Status::Ok();
}

Core::Status CampaignSession::Restore(const CampaignSessionSnapshot& snapshot)
{
  if (auto status = BattleHandoverRefusal(); !status.IsOk())
    return status;
  if (lifecycle_ == CampaignLifecycle::Completed)
    return Refused("campaign.completed",
                   "Campaign '" + campaignID_.Canonical() + "' is completed and cannot restore a snapshot");
  if (lifecycle_ == CampaignLifecycle::Terminated)
    return Refused("campaign.terminated",
                   "Campaign '" + campaignID_.Canonical() + "' is terminated and cannot restore a snapshot");
  if (eventRuntime_ != nullptr || presentationSession_ != nullptr)
    return Refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaignID_.Canonical() +
                     "' owns execution or presentation state that cannot be restored");
  if (snapshot.campaignID != campaignID_)
    return InvalidCampaign("campaign.snapshot_mismatch", "Snapshot campaign '" + snapshot.campaignID.Canonical() +
                                                           "' does not match session campaign '" +
                                                           campaignID_.Canonical() + "'");
  if (snapshot.contentRevision != contentRevision_ || snapshot.simulation.contentRevision != contentRevision_)
    return InvalidCampaign("campaign.snapshot_mismatch",
                           "Snapshot content revision does not match session content revision '" + contentRevision_ +
                             "'");
  if (snapshot.lifecycle != CampaignLifecycle::Active && snapshot.lifecycle != CampaignLifecycle::Paused)
    return InvalidCampaign("campaign.invalid_snapshot", "Campaign '" + campaignID_.Canonical() +
                                                          "' snapshot lifecycle must be active or paused to restore");
  const auto* stageDefinition = content_->Find(snapshot.currentStage);
  if (stageDefinition == nullptr || std::get_if<Content::CampaignStageDefinition>(stageDefinition) == nullptr)
    return InvalidCampaign("campaign.invalid_snapshot", "Campaign '" + campaignID_.Canonical() + "' snapshot stage '" +
                                                          snapshot.currentStage.Canonical() +
                                                          "' is not an active stage");
  if (snapshot.outcome.has_value())
    return InvalidCampaign("campaign.invalid_snapshot",
                           "Campaign '" + campaignID_.Canonical() +
                             "' snapshot with a terminal outcome cannot be restored into a live session");
  if (snapshot.counters.size() != counters_.size() || snapshot.flags.size() != flags_.size())
    return InvalidCampaign("campaign.invalid_snapshot",
                           "Campaign '" + campaignID_.Canonical() +
                             "' snapshot state collections do not match active campaign state definitions");
  for (std::size_t index = 0; index < snapshot.counters.size(); ++index)
  {
    if (snapshot.counters[index].id != counters_[index].id)
      return InvalidCampaign("campaign.invalid_snapshot",
                             "Campaign '" + campaignID_.Canonical() +
                               "' snapshot counter identities do not match active counter definitions");
    const auto* definition = FindCounterDefinition(*content_, snapshot.counters[index].id);
    if (definition == nullptr || snapshot.counters[index].value < definition->minimum ||
        snapshot.counters[index].value > definition->maximum)
      return InvalidCampaign("campaign.invalid_snapshot",
                             "Campaign '" + campaignID_.Canonical() + "' snapshot counter '" +
                               snapshot.counters[index].id.Canonical() + "' is outside its declared range");
  }
  for (std::size_t index = 0; index < snapshot.flags.size(); ++index)
    if (snapshot.flags[index].id != flags_[index].id)
      return InvalidCampaign("campaign.invalid_snapshot",
                             "Campaign '" + campaignID_.Canonical() +
                               "' snapshot flag identities do not match active flag definitions");
  if (fieldRuntime_ == nullptr)
  {
    if (snapshot.transitionCount != snapshot.simulation.completedTicks)
      return InvalidCampaign("campaign.invalid_snapshot",
                             "Campaign '" + campaignID_.Canonical() +
                               "' snapshot transition count does not match simulation completed ticks");
  }
  else if (snapshot.transitionCount > snapshot.simulation.completedTicks)
  {
    return InvalidCampaign("campaign.invalid_snapshot",
                           "Campaign '" + campaignID_.Canonical() +
                             "' snapshot transition count exceeds simulation completed ticks");
  }
  if (snapshot.simulation.paused != (snapshot.lifecycle == CampaignLifecycle::Paused))
    return InvalidCampaign("campaign.invalid_snapshot", "Campaign '" + campaignID_.Canonical() +
                                                          "' snapshot lifecycle does not match simulation pause state");
  if (fieldRuntime_ != nullptr)
  {
    if (!snapshot.field.has_value())
      return InvalidCampaign("campaign.invalid_snapshot",
                             "Campaign '" + campaignID_.Canonical() + "' snapshot is missing field world state");
    if (auto status = fieldRuntime_->ValidateSnapshot(*snapshot.field); !status.IsOk())
      return status;
    if (auto status = fieldRuntime_->ValidateStoreSnapshot(*snapshot.field, snapshot.simulation.entities);
        !status.IsOk())
      return status;
  }
  else if (snapshot.field.has_value())
  {
    return InvalidCampaign("campaign.invalid_snapshot",
                           "Campaign '" + campaignID_.Canonical() +
                             "' snapshot has field world state but the session has no field world");
  }

  if (auto status = simulation_.Restore(snapshot.simulation); !status.IsOk())
    return status;
  lifecycle_ = snapshot.lifecycle;
  currentStage_ = snapshot.currentStage;
  outcome_.reset();
  outcomeSuccess_.reset();
  counters_ = snapshot.counters;
  flags_ = snapshot.flags;
  transitionCount_ = snapshot.transitionCount;
  pending_.reset();
  lastFieldInteraction_ = Field::FieldInteractionOutcome{};
  if (fieldRuntime_ != nullptr)
  {
    if (auto status = fieldRuntime_->RestoreSnapshot(*snapshot.field); !status.IsOk())
      return status;
  }
  return Core::Status::Ok();
}

std::uint64_t CampaignSession::SemanticFingerprint() const
{
  std::string text;
  text.reserve(256 + counters_.size() * 64 + flags_.size() * 64);
  text += "ct-campaign-state-v1\n";
  text += "campaign=" + campaignID_.Canonical() + "\n";
  text += "content_revision=" + contentRevision_ + "\n";
  text += "seed=" + Sim::HexU64(seed_) + "\n";
  text += "lifecycle=" + std::string(ToString(lifecycle_)) + "\n";
  text += "stage=" + currentStage_.Canonical() + "\n";
  if (outcome_.has_value() && outcomeSuccess_.has_value())
  {
    text += "outcome=" + outcome_->Canonical() + "\n";
    text += *outcomeSuccess_ ? "outcome_success=1\n" : "outcome_success=0\n";
  }
  else
  {
    text += "outcome=none\n";
  }
  text += "transitions=" + std::to_string(transitionCount_) + "\n";
  for (const CampaignStateCounter& entry : counters_)
    text += "counter=" + entry.id.Canonical() + ":" + std::to_string(entry.value) + "\n";
  for (const CampaignStateFlag& entry : flags_)
    text += "flag=" + entry.id.Canonical() + ":" + (entry.value ? "1" : "0") + "\n";
  if (eventRuntime_ != nullptr)
  {
    text += "execution:\n";
    eventRuntime_->AppendSemanticText(text);
  }
  if (fieldRuntime_ != nullptr)
  {
    text += "field:\n";
    fieldRuntime_->AppendSemanticText(text);
  }
  text += "simulation=" + Sim::HexU64(simulation_.StateFingerprint()) + "\n";
  return Core::FNV1a64(text);
}

const Sim::Simulation& CampaignSession::Simulation() const noexcept
{
  return simulation_;
}

const Sim::EntityStore& CampaignSession::Entities() const noexcept
{
  return simulation_.Entities();
}

const std::vector<Sim::TraceEvent>& CampaignSession::Trace() const noexcept
{
  return simulation_.Trace();
}

std::string CampaignSession::TraceText() const
{
  return simulation_.TraceText();
}

std::uint64_t CampaignSession::TraceFingerprint() const
{
  return simulation_.TraceFingerprint();
}

Core::Status CampaignSession::RunProgressionSystem(Sim::SimulationContext& context)
{
  if (!pending_.has_value())
    return Core::Status::Ok();
  const bool tracing = simulation_.GetTraceOptions().enabled;
  const Content::ContentID sourceStage = currentStage_;
  PendingTransition plan = std::move(*pending_);
  pending_.reset();

  Sim::EntityID entity;
  if (auto status = context.Entities().Create(entity); !status.IsOk())
    return status;
  const std::uint64_t transitionNumber = transitionCount_ + 1;
  if (auto status =
        context.Entities().SetPayload(entity, Sim::EntityPayload{transitionNumber, plan.targetIsOutcome ? 1 : 0});
      !status.IsOk())
    return status;

  if (!plan.targetIsOutcome)
    currentStage_ = plan.target;
  else
  {
    outcome_ = plan.target;
    outcomeSuccess_ = plan.outcomeSuccess;
  }
  counters_ = std::move(plan.nextCounters);
  flags_ = std::move(plan.nextFlags);
  ++transitionCount_;

  context.Observe("campaign_transition", static_cast<std::int64_t>(transitionCount_));
  if (tracing)
  {
    std::string label = "campaign_decision:";
    label += sourceStage.Canonical();
    label.push_back(':');
    label += plan.traceInput;
    label.push_back(':');
    label += plan.target.Canonical();
    context.Observe(label, plan.targetIsOutcome ? 1 : 0);
    for (const CampaignStateCounter& entry : counters_)
    {
      std::string counterLabel = "campaign_counter:";
      counterLabel += entry.id.Canonical();
      context.Observe(counterLabel, entry.value);
    }
    for (const CampaignStateFlag& entry : flags_)
    {
      std::string flagLabel = "campaign_flag:";
      flagLabel += entry.id.Canonical();
      context.Observe(flagLabel, entry.value ? 1 : 0);
    }
    if (outcome_.has_value() && outcomeSuccess_.has_value())
    {
      std::string outcomeLabel = "campaign_outcome:";
      outcomeLabel += outcome_->Canonical();
      outcomeLabel += *outcomeSuccess_ ? ":success" : ":failure";
      context.Observe(outcomeLabel, *outcomeSuccess_ ? 1 : 0);
    }
  }
  return Core::Status::Ok();
}

Core::Status CampaignSession::ReadCounterCallback(void* context, const Content::ContentID& id, std::int64_t& out)
{
  return static_cast<CampaignSession*>(context)->Counter(id, out);
}

Core::Status CampaignSession::ReadFlagCallback(void* context, const Content::ContentID& id, bool& out)
{
  return static_cast<CampaignSession*>(context)->Flag(id, out);
}

Core::Status CampaignSession::WriteCounterCallback(void* context, const Content::ContentID& id, std::int64_t value)
{
  return static_cast<CampaignSession*>(context)->WriteScriptCounter(id, value);
}

Core::Status CampaignSession::WriteFlagCallback(void* context, const Content::ContentID& id, bool value)
{
  return static_cast<CampaignSession*>(context)->WriteScriptFlag(id, value);
}

Core::Status CampaignSession::ActorInfoCallback(void* context, Sim::EntityID actor, Sim::EntityPayload& payload,
                                                bool& hasPayload)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (!session->simulation_.Entities().IsAlive(actor))
    return InvalidCampaign("actor.invalidated", "Actor handle is not a live entity of this session");
  hasPayload = false;
  if (!session->simulation_.Entities().HasPayload(actor))
    return Core::Status::Ok();
  if (auto status = session->simulation_.Entities().GetPayload(actor, payload); !status.IsOk())
    return status;
  hasPayload = true;
  return Core::Status::Ok();
}

Core::Status CampaignSession::FieldPlaceCallback(void* context, std::string& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active field world");
  out = session->fieldRuntime_->ActivePlaceName();
  return Core::Status::Ok();
}

Core::Status CampaignSession::FieldLeaderCallback(void* context, std::int32_t& x, std::int32_t& y, std::uint64_t& steps)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active field world");
  Content::FieldDirection facing = Content::FieldDirection::South;
  return session->fieldRuntime_->LeaderInfo(x, y, facing, steps);
}

Core::Status CampaignSession::FieldObjectSolidCallback(void* context, std::string_view object, bool& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active field world");
  return session->fieldRuntime_->ObjectSolid(object, out);
}

Core::Status CampaignSession::FieldObjectPresentCallback(void* context, std::string_view object, bool& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active field world");
  return session->fieldRuntime_->ObjectPresent(object, out);
}

Core::Status CampaignSession::FieldActorPresentCallback(void* context, std::string_view actor, bool& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active field world");
  return session->fieldRuntime_->ActorPresent(actor, out);
}

Core::Status CampaignSession::FieldSetObjectSolidCallback(void* context, std::string_view object, bool solid)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->fieldRuntime_ == nullptr)
    return Refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active field world");
  return session->fieldRuntime_->SetObjectSolid(object, solid);
}

Core::Status CampaignSession::WriteScriptCounter(const Content::ContentID& id, std::int64_t value)
{
  CampaignStateCounter* state = FindCounter(counters_, id);
  const auto* definition = FindCounterDefinition(*content_, id);
  if (state == nullptr || definition == nullptr)
    return InvalidCampaign("campaign.unknown_counter",
                           "Campaign '" + campaignID_.Canonical() + "' has no counter '" + id.Canonical() + "'");
  if (value < definition->minimum || value > definition->maximum)
    return InvalidCampaign("campaign.counter_out_of_range",
                           "Campaign '" + campaignID_.Canonical() + "' counter '" + id.Canonical() + "' value " +
                             std::to_string(value) + " is outside declared range [" +
                             std::to_string(definition->minimum) + ", " + std::to_string(definition->maximum) + "]");
  state->value = value;
  return Core::Status::Ok();
}

Core::Status CampaignSession::RefreshPresentation()
{
  if (presentationSession_ == nullptr)
    return Core::Status::Ok();
  Presentation::PresentationObservation observation;
  observation.logicalTick = simulation_.CurrentTick();
  observation.stage = currentStage_.Canonical();
  if (outcome_.has_value())
  {
    observation.outcome = outcome_->Canonical();
    observation.outcomeSuccess = outcomeSuccess_.value_or(false);
  }
  if (lastFieldInteraction_.accepted)
    observation.interaction = "context:" + std::to_string(lastFieldInteraction_.context);
  if (fieldRuntime_ != nullptr)
  {
    Field::FieldSnapshot snapshot;
    if (auto status = fieldRuntime_->CaptureSnapshot(snapshot); !status.IsOk())
      return status;
    observation.sceneKey = snapshot.place.Value();
    if (observation.sceneKey.empty())
      observation.sceneKey = "default";
    auto logicalPosition = [](std::int32_t x, std::int32_t y) -> Presentation::LogicalPosition
    {
      constexpr std::int64_t CellLogicalScale = 16;
      const std::int64_t scaledX = static_cast<std::int64_t>(x) * CellLogicalScale;
      const std::int64_t scaledY = static_cast<std::int64_t>(y) * CellLogicalScale;
      return Presentation::LogicalPosition{static_cast<std::int32_t>(scaledX), static_cast<std::int32_t>(scaledY)};
    };
    Presentation::PresentationEntityObservation leader;
    leader.id = "leader";
    leader.kind = "leader";
    leader.position = logicalPosition(snapshot.leader.x, snapshot.leader.y);
    leader.state = "facing=" + std::string(Content::ToString(snapshot.leader.facing)) +
                   ";steps=" + std::to_string(snapshot.leader.steps);
    observation.entities.push_back(std::move(leader));
    for (const Field::FieldActorSnapshot& actor : snapshot.actors)
    {
      Presentation::PresentationEntityObservation entry;
      entry.id = actor.id.Value();
      entry.kind = "actor";
      entry.position = logicalPosition(actor.x, actor.y);
      entry.state = "facing=" + std::string(Content::ToString(actor.facing)) + ";steps=" + std::to_string(actor.steps);
      observation.entities.push_back(std::move(entry));
    }
    for (const Field::FieldObjectSnapshot& object : snapshot.objects)
    {
      Presentation::PresentationEntityObservation entry;
      entry.id = object.id.Value();
      entry.kind = "object";
      entry.position = logicalPosition(object.x, object.y);
      entry.state = object.solid ? "solid" : "open";
      observation.entities.push_back(std::move(entry));
    }
    std::sort(observation.entities.begin(), observation.entities.end(),
              [](const Presentation::PresentationEntityObservation& first,
                 const Presentation::PresentationEntityObservation& second)
              { return std::tie(first.id, first.kind) < std::tie(second.id, second.kind); });
  }
  else
  {
    observation.sceneKey = "default";
  }
  observation.signals = pendingPresentationSignals_;
  std::string nextFocus = presentationFocus_;
  for (const std::string& signal : observation.signals)
  {
    constexpr std::string_view FocusPrefix = "focus.";
    if (signal.size() > FocusPrefix.size() && signal.compare(0, FocusPrefix.size(), FocusPrefix) == 0)
      nextFocus = signal.substr(FocusPrefix.size());
  }
  observation.focusedElement = nextFocus;
  Presentation::PresentationFrame frame;
  if (auto status = presentationSession_->Evaluate(observation, simulation_.CurrentTick(), frame); !status.IsOk())
    return status;
  presentationFocus_ = std::move(nextFocus);
  lastPresentationFrame_ = std::move(frame);
  pendingPresentationSignals_.clear();
  return Core::Status::Ok();
}

Core::Status CampaignSession::PresentationEmitCallback(void* context, std::string_view key)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->presentationSession_ == nullptr)
    return Refused("presentation.unavailable",
                   "Campaign '" + session->campaignID_.Canonical() + "' has no active presentation show");
  if (session->presentationSession_->Retired())
    return Refused("presentation.session_retired",
                   "Campaign '" + session->campaignID_.Canonical() + "' presentation session is retired");
  if (auto status = Presentation::ValidateCapabilityToken(key); !status.IsOk())
    return status;
  if (session->pendingPresentationSignals_.size() >= session->presentationLimits_.maxSignals)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "presentation.limit_exceeded",
                               "Presentation signal queue exceeds configured limit");
  session->pendingPresentationSignals_.emplace_back(key);
  return Core::Status::Ok();
}

Core::Status CampaignSession::WriteScriptFlag(const Content::ContentID& id, bool value)
{
  CampaignStateFlag* state = FindFlag(flags_, id);
  if (state == nullptr)
    return InvalidCampaign("campaign.unknown_flag",
                           "Campaign '" + campaignID_.Canonical() + "' has no flag '" + id.Canonical() + "'");
  state->value = value;
  return Core::Status::Ok();
}

Presentation::PresentationObservation MapBattlePresentationObservation(const Battle::BattleObservation& observation,
                                                                       std::uint64_t logicalTick, std::string sceneKey)
{
  Presentation::PresentationObservation mapped;
  mapped.logicalTick = logicalTick;
  mapped.sceneKey = std::move(sceneKey);
  if (mapped.sceneKey.empty())
    mapped.sceneKey = "battle";
  mapped.stage = mapped.sceneKey;
  Presentation::PresentationEntityObservation entity;
  entity.id = observation.subject.empty() ? observation.kind : observation.subject;
  entity.kind = "battle";
  entity.position = Presentation::LogicalPosition{0, 0};
  entity.state = observation.kind + ":" + observation.key + "=" + std::to_string(observation.value);
  entity.visible = true;
  mapped.entities.push_back(std::move(entity));
  mapped.signals.push_back(observation.kind);
  return mapped;
}

} // namespace CT::Campaign
