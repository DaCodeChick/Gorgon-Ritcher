#include "content_text.hpp"

#include <ct/content/resolver.hpp>
#include <ct/core/text.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace CT::Content
{

namespace
{

struct BaseEntry final
{
  const ContentDefinition* definition{nullptr};
  const ContentPackage* owner{nullptr};
};

struct Modifier final
{
  const ContentPackage* package{nullptr};
  const ContentOperation* operation{nullptr};
};

struct WorkingRecord final
{
  ContentDefinition definition{};
  DefinitionStatus status{DefinitionStatus::Resolved};
  std::vector<CompositionHistoryEntry> history{};
};

struct ReferenceSite final
{
  const ContentReference* reference{nullptr};
  std::string_view requiredFamily{};
  bool stageOrOutcome{false};
};

using BaseMap = std::map<ContentID, BaseEntry>;
using ClosureMap = std::map<PackageID, std::set<PackageID>>;

void AppendReference(std::string& out, const ContentReference& reference)
{
  out += reference.expectedFamily.Value();
  out += '@';
  out += reference.target.Canonical();
}

void AppendSyntheticDefinitionLine(std::string& out, const SyntheticDefinition& definition)
{
  out += "definition id=";
  out += DefinitionID(definition).Canonical();
  out += " family=";
  out += SyntheticFamilyName(definition);
  if (const auto* trait = std::get_if<SyntheticTraitDefinition>(&definition))
  {
    out += " payload=trait label=";
    Core::AppendCanonicalText(out, trait->label);
    out += " magnitude=";
    out += std::to_string(trait->magnitude);
  }
  else
  {
    const auto& option = std::get<SyntheticOptionDefinition>(definition);
    out += " payload=option label=";
    Core::AppendCanonicalText(out, option.label);
    out += " value=";
    out += std::to_string(option.value);
    out += " trait=";
    if (option.trait.has_value())
      AppendReference(out, *option.trait);
    else
      out += "none";
  }
  out += '\n';
}

std::vector<CampaignCondition> SortedConditions(const std::vector<CampaignCondition>& conditions)
{
  std::vector<CampaignCondition> sorted = conditions;
  std::sort(sorted.begin(), sorted.end(),
            [](const CampaignCondition& first, const CampaignCondition& second)
            {
              const std::string_view firstKind = ToString(first.kind);
              const std::string_view secondKind = ToString(second.kind);
              return std::tie(firstKind, first.target.target, first.value) <
                     std::tie(secondKind, second.target.target, second.value);
            });
  return sorted;
}

void AppendCampaignStageRecords(std::string& out, const ContentID& stageID, const CampaignStageDefinition& stage)
{
  std::vector<CampaignTransition> transitions = stage.transitions;
  std::sort(transitions.begin(), transitions.end(),
            [](const CampaignTransition& first, const CampaignTransition& second)
            { return first.input < second.input; });
  for (const CampaignTransition& transition : transitions)
  {
    out += "stage_transition stage=";
    Core::AppendCanonicalText(out, stageID.Canonical());
    out += " input=";
    Core::AppendCanonicalText(out, transition.input);
    out += " target=";
    AppendReference(out, transition.target);
    out += " conditions=";
    out += std::to_string(transition.conditions.size());
    out += " effects=";
    out += std::to_string(transition.effects.size());
    out += '\n';
    const std::vector<CampaignCondition> conditions = SortedConditions(transition.conditions);
    for (std::size_t index = 0; index < conditions.size(); ++index)
    {
      out += "stage_condition stage=";
      Core::AppendCanonicalText(out, stageID.Canonical());
      out += " input=";
      Core::AppendCanonicalText(out, transition.input);
      out += " index=";
      out += std::to_string(index);
      out += " kind=";
      out += ToString(conditions[index].kind);
      out += " target=";
      AppendReference(out, conditions[index].target);
      out += " value=";
      out += std::to_string(conditions[index].value);
      out += '\n';
    }
    for (std::size_t index = 0; index < transition.effects.size(); ++index)
    {
      out += "stage_effect stage=";
      Core::AppendCanonicalText(out, stageID.Canonical());
      out += " input=";
      Core::AppendCanonicalText(out, transition.input);
      out += " index=";
      out += std::to_string(index);
      out += " kind=";
      out += ToString(transition.effects[index].kind);
      out += " target=";
      AppendReference(out, transition.effects[index].target);
      out += " value=";
      out += std::to_string(transition.effects[index].value);
      out += '\n';
    }
  }
}

void AppendFieldWorldDefinition(std::string& out, const ContentID& id, const FieldWorldDefinition& source)
{
  FieldWorldDefinition world = source;
  NormalizeFieldWorldDefinition(world);
  out += " payload=field_world label=";
  Core::AppendCanonicalText(out, world.label);
  out += " description=";
  Core::AppendCanonicalText(out, world.description);
  out += " start_place=";
  Core::AppendCanonicalText(out, world.startPlace);
  out += " start_x=";
  out += std::to_string(world.startX);
  out += " start_y=";
  out += std::to_string(world.startY);
  out += " leader=";
  Core::AppendCanonicalText(out, world.leader);
  out += " maps=";
  out += std::to_string(world.maps.size());
  out += " places=";
  out += std::to_string(world.places.size());
  out += " actors=";
  out += std::to_string(world.actors.size());
  out += " objects=";
  out += std::to_string(world.objects.size());
  out += '\n';
  for (const FieldMapDefinition& map : world.maps)
  {
    out += "field_map world=";
    Core::AppendCanonicalText(out, id.Canonical());
    out += " name=";
    Core::AppendCanonicalText(out, map.name);
    out += " label=";
    Core::AppendCanonicalText(out, map.label);
    out += " width=";
    out += std::to_string(map.width);
    out += " height=";
    out += std::to_string(map.height);
    out += '\n';
    for (std::size_t rowIndex = 0; rowIndex < map.rows.size(); ++rowIndex)
    {
      out += "field_row world=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " map=";
      Core::AppendCanonicalText(out, map.name);
      out += " index=";
      out += std::to_string(rowIndex);
      out += " row=";
      Core::AppendCanonicalText(out, map.rows[rowIndex]);
      out += '\n';
    }
  }
  for (const FieldPlaceDefinition& place : world.places)
  {
    out += "field_place world=";
    Core::AppendCanonicalText(out, id.Canonical());
    out += " name=";
    Core::AppendCanonicalText(out, place.name);
    out += " label=";
    Core::AppendCanonicalText(out, place.label);
    out += " map=";
    Core::AppendCanonicalText(out, place.map);
    out += " connections=";
    out += std::to_string(place.connections.size());
    out += '\n';
    for (const FieldConnection& connection : place.connections)
    {
      out += "field_connection world=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " place=";
      Core::AppendCanonicalText(out, place.name);
      out += " from_x=";
      out += std::to_string(connection.fromX);
      out += " from_y=";
      out += std::to_string(connection.fromY);
      out += " target=";
      Core::AppendCanonicalText(out, connection.targetPlace);
      out += " to_x=";
      out += std::to_string(connection.toX);
      out += " to_y=";
      out += std::to_string(connection.toY);
      out += '\n';
    }
  }
  for (const FieldActorDefinition& actor : world.actors)
  {
    out += "field_actor world=";
    Core::AppendCanonicalText(out, id.Canonical());
    out += " name=";
    Core::AppendCanonicalText(out, actor.name);
    out += " label=";
    Core::AppendCanonicalText(out, actor.label);
    out += " role=";
    Core::AppendCanonicalText(out, ToString(actor.role));
    out += " persistent=";
    out += actor.persistent ? "1" : "0";
    out += " place=";
    Core::AppendCanonicalText(out, actor.place);
    out += " has_position=";
    out += actor.hasPosition ? "1" : "0";
    out += " x=";
    out += std::to_string(actor.x);
    out += " y=";
    out += std::to_string(actor.y);
    out += " facing=";
    Core::AppendCanonicalText(out, ToString(actor.facing));
    out += " interaction=";
    if (actor.interaction.has_value())
      AppendReference(out, *actor.interaction);
    else
      out += "none";
    out += '\n';
  }
  for (const FieldObjectDefinition& object : world.objects)
  {
    out += "field_object world=";
    Core::AppendCanonicalText(out, id.Canonical());
    out += " name=";
    Core::AppendCanonicalText(out, object.name);
    out += " label=";
    Core::AppendCanonicalText(out, object.label);
    out += " place=";
    Core::AppendCanonicalText(out, object.place);
    out += " x=";
    out += std::to_string(object.x);
    out += " y=";
    out += std::to_string(object.y);
    out += " blocking=";
    out += object.blocking ? "1" : "0";
    out += " persistent=";
    out += object.persistent ? "1" : "0";
    out += " interaction=";
    if (object.interaction.has_value())
      AppendReference(out, *object.interaction);
    else
      out += "none";
    out += '\n';
  }
}

void AppendRequirementRecords(std::string& out, const ContentID& holder, std::string_view recordKind,
                              std::vector<PresentationCapabilityRequirement> requirements)
{
  std::sort(requirements.begin(), requirements.end(),
            [](const PresentationCapabilityRequirement& first, const PresentationCapabilityRequirement& second)
            {
              if (first.capability != second.capability)
                return first.capability < second.capability;
              if (first.minVersion != second.minVersion)
                return first.minVersion < second.minVersion;
              if (first.fallbackCapability != second.fallbackCapability)
                return first.fallbackCapability < second.fallbackCapability;
              return first.fallbackVersion < second.fallbackVersion;
            });
  for (const PresentationCapabilityRequirement& requirement : requirements)
  {
    out += recordKind;
    out += " holder=";
    Core::AppendCanonicalText(out, holder.Canonical());
    out += " capability=";
    Core::AppendCanonicalText(out, requirement.capability);
    out += " version=";
    out += std::to_string(requirement.minVersion);
    out += " fallback=";
    if (requirement.fallbackCapability.empty())
      out += "none";
    else
    {
      Core::AppendCanonicalText(out, requirement.fallbackCapability);
      out += '@';
      out += std::to_string(requirement.fallbackVersion);
    }
    out += '\n';
  }
}

void AppendRequirementSummary(std::string& out, const std::vector<PresentationCapabilityRequirement>& requirements)
{
  out += " requirements=";
  out += std::to_string(requirements.size());
}

void AppendPresentationDefinition(std::string& out, const ContentID& id, const ContentDefinition& definition)
{
  if (const auto* visual = std::get_if<PresentationVisualDefinition>(&definition))
  {
    PresentationVisualDefinition value = *visual;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_visual label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " kind=";
    Core::AppendCanonicalText(out, ToString(value.kind));
    out += " width=";
    out += std::to_string(value.width);
    out += " height=";
    out += std::to_string(value.height);
    out += " color_mode=";
    Core::AppendCanonicalText(out, ToString(value.colorMode));
    out += " palette=";
    out += std::to_string(value.palette.size());
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (std::size_t index = 0; index < value.palette.size(); ++index)
    {
      out += "presentation_palette visual=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " index=";
      out += std::to_string(index);
      out += " color=";
      Core::AppendCanonicalText(out, value.palette[index]);
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* animation = std::get_if<PresentationAnimationDefinition>(&definition))
  {
    PresentationAnimationDefinition value = *animation;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_animation label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " loop=";
    out += value.loop ? "1" : "0";
    out += " frames=";
    out += std::to_string(value.frames.size());
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (std::size_t index = 0; index < value.frames.size(); ++index)
    {
      out += "presentation_animation_frame animation=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " index=";
      out += std::to_string(index);
      out += " visual=";
      AppendReference(out, value.frames[index].visual);
      out += " hold=";
      out += std::to_string(value.frames[index].holdTicks);
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* scene = std::get_if<PresentationSceneDefinition>(&definition))
  {
    PresentationSceneDefinition value = *scene;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_scene label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " backdrop=";
    Core::AppendCanonicalText(out, value.backdropColor);
    out += " camera=";
    out += std::to_string(value.camera.x);
    out += ',';
    out += std::to_string(value.camera.y);
    out += ',';
    out += std::to_string(value.camera.zoom);
    out += ',';
    out += std::to_string(value.camera.viewportX);
    out += ',';
    out += std::to_string(value.camera.viewportY);
    out += ',';
    out += std::to_string(value.camera.viewportWidth);
    out += ',';
    out += std::to_string(value.camera.viewportHeight);
    out += " transition=";
    Core::AppendCanonicalText(out, ToString(value.transition.kind));
    out += '@';
    out += std::to_string(value.transition.ticks);
    out += " layers=";
    out += std::to_string(value.layers.size());
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (const PresentationLayerDefinition& layer : value.layers)
    {
      out += "presentation_layer scene=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " name=";
      Core::AppendCanonicalText(out, layer.name);
      out += " visual=";
      if (layer.visual.has_value())
        AppendReference(out, *layer.visual);
      else
        out += "none";
      out += " animation=";
      if (layer.animation.has_value())
        AppendReference(out, *layer.animation);
      else
        out += "none";
      out += " position=";
      out += std::to_string(layer.x);
      out += ',';
      out += std::to_string(layer.y);
      out += " order=";
      out += std::to_string(layer.order);
      out += " opacity=";
      out += std::to_string(layer.opacity);
      out += " parallax=";
      out += std::to_string(layer.parallax);
      out += " visible=";
      out += layer.visible ? "1" : "0";
      out += " blend=";
      Core::AppendCanonicalText(out, ToString(layer.blend));
      out += " effect=";
      Core::AppendCanonicalText(out, ToString(layer.effect));
      out += " effect_params=";
      out += std::to_string(layer.effectParam1);
      out += ',';
      out += std::to_string(layer.effectParam2);
      out += " clip=";
      if (layer.hasClip)
      {
        out += std::to_string(layer.clipX);
        out += ',';
        out += std::to_string(layer.clipY);
        out += ',';
        out += std::to_string(layer.clipWidth);
        out += ',';
        out += std::to_string(layer.clipHeight);
      }
      else
      {
        out += "none";
      }
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* font = std::get_if<PresentationFontDefinition>(&definition))
  {
    PresentationFontDefinition value = *font;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_font label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " family=";
    Core::AppendCanonicalText(out, value.family);
    out += " style=";
    Core::AppendCanonicalText(out, value.style);
    out += " proportional=";
    out += value.proportional ? "1" : "0";
    out += " ascent=";
    out += std::to_string(value.ascent);
    out += " descent=";
    out += std::to_string(value.descent);
    out += " ranges=";
    out += std::to_string(value.glyphRanges.size());
    out += " fallback=";
    if (value.fallback.has_value())
      AppendReference(out, *value.fallback);
    else
      out += "none";
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (const PresentationGlyphRange& range : value.glyphRanges)
    {
      out += "presentation_glyph_range font=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " first=";
      out += std::to_string(range.first);
      out += " last=";
      out += std::to_string(range.last);
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* text = std::get_if<PresentationTextDefinition>(&definition))
  {
    PresentationTextDefinition value = *text;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_text label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " key=";
    Core::AppendCanonicalText(out, value.key);
    out += " execution_family=";
    Core::AppendCanonicalText(out, ToString(value.executionFamily));
    out += " default_locale=";
    Core::AppendCanonicalText(out, value.defaultLocale);
    out += " default_text=";
    Core::AppendCanonicalText(out, value.defaultText);
    out += " entries=";
    out += std::to_string(value.entries.size());
    out += " font=";
    if (value.font.has_value())
      AppendReference(out, *value.font);
    else
      out += "none";
    out += " fallback_locale=";
    if (value.fallbackLocale.empty())
      out += "none";
    else
      Core::AppendCanonicalText(out, value.fallbackLocale);
    out += " alignment=";
    Core::AppendCanonicalText(out, value.alignment);
    out += " max_width=";
    out += std::to_string(value.maxWidth);
    out += " max_lines=";
    out += std::to_string(value.maxLines);
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (const PresentationTextEntry& entry : value.entries)
    {
      out += "presentation_text_entry text=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " locale=";
      Core::AppendCanonicalText(out, entry.locale);
      out += " value=";
      Core::AppendCanonicalText(out, entry.text);
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* ui = std::get_if<PresentationUIDefinition>(&definition))
  {
    PresentationUIDefinition value = *ui;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_ui label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " initial_focus=";
    if (value.initialFocus.empty())
      out += "none";
    else
      Core::AppendCanonicalText(out, value.initialFocus);
    out += " elements=";
    out += std::to_string(value.elements.size());
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (const PresentationUIElementDefinition& element : value.elements)
    {
      out += "presentation_ui_element ui=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " name=";
      Core::AppendCanonicalText(out, element.name);
      out += " kind=";
      Core::AppendCanonicalText(out, element.kind);
      out += " rect=";
      out += std::to_string(element.x);
      out += ',';
      out += std::to_string(element.y);
      out += ',';
      out += std::to_string(element.width);
      out += ',';
      out += std::to_string(element.height);
      out += " order=";
      out += std::to_string(element.order);
      out += " visible=";
      out += element.visible ? "1" : "0";
      out += " focusable=";
      out += element.focusable ? "1" : "0";
      out += " action=";
      if (element.action.empty())
        out += "none";
      else
        Core::AppendCanonicalText(out, element.action);
      out += " text=";
      if (element.text.has_value())
        AppendReference(out, *element.text);
      else
        out += "none";
      out += " visual=";
      if (element.visual.has_value())
        AppendReference(out, *element.visual);
      else
        out += "none";
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* audio = std::get_if<PresentationAudioDefinition>(&definition))
  {
    PresentationAudioDefinition value = *audio;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_audio label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " kind=";
    Core::AppendCanonicalText(out, ToString(value.kind));
    out += " representation=";
    Core::AppendCanonicalText(out, ToString(value.representation));
    out += " tempo=";
    out += std::to_string(value.tempo);
    out += " loop=";
    out += value.loop ? "1" : "0";
    out += " loop_start=";
    out += std::to_string(value.loopStart);
    out += " loop_end=";
    out += std::to_string(value.loopEnd);
    out += " steps=";
    out += std::to_string(value.steps.size());
    out += " sample_frames=";
    out += std::to_string(value.sampleFrames);
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (std::size_t index = 0; index < value.steps.size(); ++index)
    {
      const PresentationAudioStep& step = value.steps[index];
      out += "presentation_audio_step audio=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " index=";
      out += std::to_string(index);
      out += " tick=";
      out += std::to_string(step.tick);
      out += " tone=";
      out += std::to_string(step.tone);
      out += " duration=";
      out += std::to_string(step.durationTicks);
      out += " gain=";
      out += std::to_string(step.gain);
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* cue = std::get_if<PresentationCueDefinition>(&definition))
  {
    PresentationCueDefinition value = *cue;
    NormalizePresentationDefinition(value);
    out += " payload=presentation_cue label=";
    Core::AppendCanonicalText(out, value.label);
    out += " description=";
    Core::AppendCanonicalText(out, value.description);
    out += " entries=";
    out += std::to_string(value.entries.size());
    AppendRequirementSummary(out, value.requirements);
    out += '\n';
    for (const PresentationCueEntry& entry : value.entries)
    {
      out += "presentation_cue_entry cue=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " tick=";
      out += std::to_string(entry.tick);
      out += " action=";
      Core::AppendCanonicalText(out, ToString(entry.action));
      out += " audio=";
      if (entry.audio.has_value())
        AppendReference(out, *entry.audio);
      else
        out += "none";
      out += " gain=";
      out += std::to_string(entry.gain);
      out += " duration=";
      out += std::to_string(entry.durationTicks);
      out += " loop=";
      out += entry.loop ? "1" : "0";
      out += '\n';
    }
    AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
    return;
  }
  const auto& show = std::get<PresentationShowDefinition>(definition);
  PresentationShowDefinition value = show;
  NormalizePresentationDefinition(value);
  out += " payload=presentation_show label=";
  Core::AppendCanonicalText(out, value.label);
  out += " description=";
  Core::AppendCanonicalText(out, value.description);
  out += " scene=";
  AppendReference(out, value.scene);
  out += " ui=";
  AppendReference(out, value.ui);
  out += " cue=";
  AppendReference(out, value.cue);
  out += " texts=";
  out += std::to_string(value.texts.size());
  out += " font=";
  if (value.font.has_value())
    AppendReference(out, *value.font);
  else
    out += "none";
  out += " default_locale=";
  Core::AppendCanonicalText(out, value.defaultLocale);
  out += " fallback_locale=";
  Core::AppendCanonicalText(out, value.fallbackLocale);
  AppendRequirementSummary(out, value.requirements);
  out += '\n';
  for (const ContentReference& text : value.texts)
  {
    out += "presentation_show_text show=";
    Core::AppendCanonicalText(out, id.Canonical());
    out += " text=";
    AppendReference(out, text);
    out += '\n';
  }
  AppendRequirementRecords(out, id, "presentation_requirement", value.requirements);
}

void AppendBattleDeltaList(std::string& out, const std::vector<BattleDelta>& deltas)
{
  out += std::to_string(deltas.size());
  for (const BattleDelta& delta : deltas)
  {
    out += ':';
    out += delta.attribute.Canonical();
    out += '=';
    out += std::to_string(delta.amount);
  }
}

void AppendBattleDefinition(std::string& out, const ContentID& id, const BattleProfileDefinition& value)
{
  out += " payload=battle_profile id=";
  Core::AppendCanonicalText(out, id.Canonical());
  out += " label=";
  Core::AppendCanonicalText(out, value.label);
  out += " description=";
  Core::AppendCanonicalText(out, value.description);
  out += " version=" + std::to_string(value.providerVersion);
  out += " script=";
  AppendReference(out, value.script);
  out += " provider=" + value.providerTag;
  out += " player_team=" + value.playerTeam;
  out += " scheduling=" + std::string(ToString(value.scheduling));
  out += " threshold=" + std::to_string(value.readyThreshold);
  out += " reset=" + std::to_string(value.readyReset);
  out += " initial=" + std::to_string(value.initialReadiness);
  out += " party_max=" + std::to_string(value.partyMaxActive);
  out += " progression=" + std::to_string(value.progressionXpPerLevel);
  out += " progression_attr=" + value.progressionAttribute.Canonical();
  out += " hooks=" + std::to_string(value.hooks.size());
  for (const BattleHookBinding& hook : value.hooks)
    out += ":" + hook.hook + "=" + hook.function;
  out += " outcomes=" + std::to_string(value.outcomes.size());
  for (const BattleOutcomeDefinition& outcome : value.outcomes)
    out += ":" + outcome.token + "=" + (outcome.success ? "1" : "0");
  out += " attributes=" + std::to_string(value.attributes.size());
  for (const BattleAttributeDefinition& attribute : value.attributes)
  {
    out += ':' + attribute.id.Canonical() + '=';
    Core::AppendCanonicalText(out, attribute.label);
    out += ":" + std::to_string(attribute.minimum) + "/" + std::to_string(attribute.maximum) + "/" +
           std::to_string(attribute.initial) + (attribute.defeatAtMinimum ? "/d" : "");
  }
  out += " statuses=" + std::to_string(value.statuses.size());
  for (const BattleStatusDefinition& status : value.statuses)
  {
    out += ':' + status.id.Canonical() + "=" + std::to_string(status.duration) + "/" +
           std::string(ToString(status.stacking)) + (status.preventsAction ? "/p" : "");
    AppendBattleDeltaList(out, status.modifiers);
    AppendBattleDeltaList(out, status.periodic);
  }
  out += " actions=" + std::to_string(value.actions.size());
  for (const BattleActionDefinition& action : value.actions)
  {
    out += ':' + action.id.Canonical() + "=";
    Core::AppendCanonicalText(out, action.label);
    out += ":" + std::string(ToString(action.targetMode));
    AppendBattleDeltaList(out, action.costs);
    AppendBattleDeltaList(out, action.baseDeltas);
    out += action.appliesStatus.has_value() ? "/" + action.appliesStatus->Canonical() : "/none";
    out += ":" + std::to_string(action.statusTurns) + ":" + std::to_string(action.moveDx) + "," +
           std::to_string(action.moveDy) + ":" + std::to_string(action.rollBound);
  }
  out += " equipment=" + std::to_string(value.equipment.size());
  for (const BattleEquipmentDefinition& equipment : value.equipment)
  {
    out += ':' + equipment.id.Canonical() + '=';
    Core::AppendCanonicalText(out, equipment.label);
    out += ':' + equipment.slot;
    AppendBattleDeltaList(out, equipment.bonuses);
  }
  out += " characters=" + std::to_string(value.characters.size());
  for (const BattleCharacterDefinition& character : value.characters)
  {
    out += ':' + character.id.Canonical() + '=';
    Core::AppendCanonicalText(out, character.label);
    AppendBattleDeltaList(out, character.attributes);
    for (const ContentID& action : character.actions)
      out += "/a=" + action.Canonical();
    for (const ContentID& equipment : character.equipment)
      out += "/e=" + equipment.Canonical();
    for (const std::string& slot : character.equipmentSlots)
      out += "/s=" + slot;
    for (const std::string& tag : character.tags)
      out += "/t=" + tag;
  }
  out += " encounters=" + std::to_string(value.encounters.size());
  for (const BattleEncounterDefinition& encounter : value.encounters)
  {
    out += ':' + encounter.id.Canonical() + '=';
    Core::AppendCanonicalText(out, encounter.label);
    for (const BattleEncounterParticipant& participant : encounter.participants)
    {
      out += "/p=" + participant.slot + ":" + participant.character.Canonical() + ':' + participant.team + ':' +
             std::string(ToString(participant.controller)) + ":" + std::to_string(participant.x) + "," +
             std::to_string(participant.y);
      for (const ContentID& equipment : participant.equipment)
        out += "/e=" + equipment.Canonical();
    }
    for (const BattleRewardDefinition& reward : encounter.rewards)
    {
      out += "/r=" + reward.token;
      AppendReference(out, reward.counter);
      out += ":" + std::to_string(reward.base) + (reward.progression ? ":progress" : "");
    }
    for (const BattleConsequenceDefinition& consequence : encounter.consequences)
    {
      out += "/c=" + consequence.token;
      AppendReference(out, consequence.flag);
      out += consequence.value ? ":1" : ":0";
    }
  }
  out += '\n';
}

void AppendDefinitionLine(std::string& out, const ContentDefinition& definition)
{
  if (const auto* trait = std::get_if<SyntheticTraitDefinition>(&definition))
  {
    AppendSyntheticDefinitionLine(out, SyntheticDefinition{*trait});
    return;
  }
  if (const auto* option = std::get_if<SyntheticOptionDefinition>(&definition))
  {
    AppendSyntheticDefinitionLine(out, SyntheticDefinition{*option});
    return;
  }
  const ContentID& id = DefinitionID(definition);
  out += "definition id=";
  out += id.Canonical();
  out += " family=";
  out += DefinitionFamilyName(definition);
  if (const auto* campaign = std::get_if<CampaignDefinition>(&definition))
  {
    out += " payload=definition label=";
    Core::AppendCanonicalText(out, campaign->label);
    out += " description=";
    Core::AppendCanonicalText(out, campaign->description);
    out += " profile=";
    Core::AppendCanonicalText(out, campaign->profileName);
    std::vector<PackageID> roots = campaign->rootPackages;
    std::sort(roots.begin(), roots.end());
    out += " roots=";
    for (std::size_t index = 0; index < roots.size(); ++index)
    {
      if (index != 0u)
        out += ',';
      Core::AppendCanonicalText(out, roots[index].Value());
    }
    out += " bootstrap=";
    AppendReference(out, campaign->bootstrap);
    out += '\n';
    return;
  }
  if (const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&definition))
  {
    out += " payload=bootstrap label=";
    Core::AppendCanonicalText(out, bootstrap->label);
    out += " stage=";
    AppendReference(out, bootstrap->initialStage);
    std::vector<CampaignCounterInitial> counters = bootstrap->initialCounters;
    std::sort(counters.begin(), counters.end(),
              [](const CampaignCounterInitial& first, const CampaignCounterInitial& second)
              { return first.counter.target < second.counter.target; });
    std::vector<CampaignFlagInitial> flags = bootstrap->initialFlags;
    std::sort(flags.begin(), flags.end(), [](const CampaignFlagInitial& first, const CampaignFlagInitial& second)
              { return first.flag.target < second.flag.target; });
    out += " counters=";
    out += std::to_string(counters.size());
    out += " flags=";
    out += std::to_string(flags.size());
    out += '\n';
    for (const CampaignCounterInitial& entry : counters)
    {
      out += "bootstrap_counter bootstrap=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " target=";
      AppendReference(out, entry.counter);
      out += " value=";
      out += std::to_string(entry.value);
      out += '\n';
    }
    for (const CampaignFlagInitial& entry : flags)
    {
      out += "bootstrap_flag bootstrap=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " target=";
      AppendReference(out, entry.flag);
      out += " value=";
      out += entry.value ? "1" : "0";
      out += '\n';
    }
    if (bootstrap->fieldWorld.has_value())
    {
      out += "bootstrap_field bootstrap=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " target=";
      AppendReference(out, *bootstrap->fieldWorld);
      out += '\n';
    }
    if (bootstrap->presentation.has_value())
    {
      out += "bootstrap_presentation bootstrap=";
      Core::AppendCanonicalText(out, id.Canonical());
      out += " target=";
      AppendReference(out, *bootstrap->presentation);
      out += '\n';
    }
    return;
  }
  if (const auto* counter = std::get_if<CampaignCounterDefinition>(&definition))
  {
    out += " payload=counter label=";
    Core::AppendCanonicalText(out, counter->label);
    out += " minimum=";
    out += std::to_string(counter->minimum);
    out += " maximum=";
    out += std::to_string(counter->maximum);
    out += " initial=";
    out += std::to_string(counter->initialValue);
    out += '\n';
    return;
  }
  if (const auto* flag = std::get_if<CampaignFlagDefinition>(&definition))
  {
    out += " payload=flag label=";
    Core::AppendCanonicalText(out, flag->label);
    out += '\n';
    return;
  }
  if (const auto* stage = std::get_if<CampaignStageDefinition>(&definition))
  {
    out += " payload=stage label=";
    Core::AppendCanonicalText(out, stage->label);
    out += " description=";
    Core::AppendCanonicalText(out, stage->description);
    out += " transitions=";
    out += std::to_string(stage->transitions.size());
    out += '\n';
    AppendCampaignStageRecords(out, id, *stage);
    return;
  }
  if (const auto* outcome = std::get_if<CampaignOutcomeDefinition>(&definition))
  {
    out += " payload=outcome label=";
    Core::AppendCanonicalText(out, outcome->label);
    out += " description=";
    Core::AppendCanonicalText(out, outcome->description);
    out += " success=";
    out += outcome->success ? "1" : "0";
    out += '\n';
    return;
  }
  if (const auto* script = std::get_if<ScriptDefinition>(&definition))
  {
    out += " payload=script label=";
    Core::AppendCanonicalText(out, script->label);
    out += " description=";
    Core::AppendCanonicalText(out, script->description);
    out += " source=";
    Core::AppendCanonicalText(out, script->source);
    out += " entry=";
    Core::AppendCanonicalText(out, script->entry);
    out += " host_api=";
    out += std::to_string(script->hostAPIVersion);
    std::vector<std::string> capabilities = script->requestedCapabilities;
    std::sort(capabilities.begin(), capabilities.end());
    out += " capabilities=";
    for (std::size_t index = 0; index < capabilities.size(); ++index)
    {
      if (index != 0u)
        out += ',';
      Core::AppendCanonicalText(out, capabilities[index]);
    }
    out += '\n';
    return;
  }
  if (const auto* fieldWorld = std::get_if<FieldWorldDefinition>(&definition))
  {
    AppendFieldWorldDefinition(out, id, *fieldWorld);
    return;
  }
  if (const auto* battle = std::get_if<BattleProfileDefinition>(&definition))
  {
    AppendBattleDefinition(out, id, *battle);
    return;
  }
  if (!std::holds_alternative<EventDefinition>(definition))
  {
    AppendPresentationDefinition(out, id, definition);
    return;
  }
  const auto& event = std::get<EventDefinition>(definition);
  out += " payload=event label=";
  Core::AppendCanonicalText(out, event.label);
  out += " description=";
  Core::AppendCanonicalText(out, event.description);
  out += " trigger=";
  Core::AppendCanonicalText(out, event.trigger);
  out += " context=";
  Core::AppendCanonicalText(out, ToString(event.context));
  out += " script=";
  AppendReference(out, event.script);
  out += '\n';
}

std::string_view ActionFamilyName(const CompositionAction& action) noexcept
{
  if (std::holds_alternative<SyntheticTraitReplacement>(action) ||
      std::holds_alternative<SyntheticTraitOverlay>(action))
    return SyntheticTraitFamily;
  if (std::holds_alternative<SyntheticOptionReplacement>(action) ||
      std::holds_alternative<SyntheticOptionOverlay>(action))
    return SyntheticOptionFamily;
  if (std::holds_alternative<CampaignDefinitionReplacement>(action))
    return CampaignDefinitionFamily;
  if (std::holds_alternative<CampaignBootstrapReplacement>(action))
    return CampaignBootstrapFamily;
  if (std::holds_alternative<CampaignCounterReplacement>(action))
    return CampaignCounterFamily;
  if (std::holds_alternative<CampaignFlagReplacement>(action))
    return CampaignFlagFamily;
  if (std::holds_alternative<CampaignStageReplacement>(action) || std::holds_alternative<CampaignStageOverlay>(action))
    return CampaignStageFamily;
  if (std::holds_alternative<CampaignOutcomeReplacement>(action) ||
      std::holds_alternative<CampaignOutcomeOverlay>(action))
    return CampaignOutcomeFamily;
  if (std::holds_alternative<ScriptDefinitionReplacement>(action))
    return ScriptDefinitionFamily;
  if (std::holds_alternative<EventDefinitionReplacement>(action))
    return EventDefinitionFamily;
  if (std::holds_alternative<FieldWorldReplacement>(action))
    return FieldWorldFamily;
  if (std::holds_alternative<PresentationVisualReplacement>(action))
    return PresentationVisualFamily;
  if (std::holds_alternative<PresentationAnimationReplacement>(action))
    return PresentationAnimationFamily;
  if (std::holds_alternative<PresentationSceneReplacement>(action))
    return PresentationSceneFamily;
  if (std::holds_alternative<PresentationFontReplacement>(action))
    return PresentationFontFamily;
  if (std::holds_alternative<PresentationTextReplacement>(action))
    return PresentationTextFamily;
  if (std::holds_alternative<PresentationUIReplacement>(action))
    return PresentationUIFamily;
  if (std::holds_alternative<PresentationAudioReplacement>(action))
    return PresentationAudioFamily;
  if (std::holds_alternative<PresentationCueReplacement>(action))
    return PresentationCueFamily;
  if (std::holds_alternative<PresentationShowReplacement>(action))
    return PresentationShowFamily;
  if (std::holds_alternative<BattleProfileReplacement>(action))
    return BattleProfileFamily;
  return {};
}

void CollectTransitionReferences(const std::vector<CampaignTransition>& transitions, std::vector<ReferenceSite>& out)
{
  for (const CampaignTransition& transition : transitions)
  {
    for (const CampaignCondition& condition : transition.conditions)
    {
      const std::string_view required =
        condition.kind == CampaignConditionKind::FlagEquals ? CampaignFlagFamily : CampaignCounterFamily;
      out.push_back(ReferenceSite{&condition.target, required, false});
    }
    for (const CampaignEffect& effect : transition.effects)
    {
      const std::string_view required =
        effect.kind == CampaignEffectKind::FlagSet ? CampaignFlagFamily : CampaignCounterFamily;
      out.push_back(ReferenceSite{&effect.target, required, false});
    }
    out.push_back(ReferenceSite{&transition.target, {}, true});
  }
}

void CollectDefinitionReferences(const ContentDefinition& definition, std::vector<ReferenceSite>& out)
{
  if (const auto* option = std::get_if<SyntheticOptionDefinition>(&definition))
  {
    if (option->trait.has_value())
      out.push_back(ReferenceSite{&(*option->trait), SyntheticTraitFamily, false});
  }
  else if (const auto* campaign = std::get_if<CampaignDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&campaign->bootstrap, CampaignBootstrapFamily, false});
  }
  else if (const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&bootstrap->initialStage, CampaignStageFamily, false});
    if (bootstrap->fieldWorld.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->fieldWorld), FieldWorldFamily, false});
    if (bootstrap->presentation.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->presentation), PresentationShowFamily, false});
    for (const CampaignCounterInitial& entry : bootstrap->initialCounters)
      out.push_back(ReferenceSite{&entry.counter, CampaignCounterFamily, false});
    for (const CampaignFlagInitial& entry : bootstrap->initialFlags)
      out.push_back(ReferenceSite{&entry.flag, CampaignFlagFamily, false});
  }
  else if (const auto* stage = std::get_if<CampaignStageDefinition>(&definition))
  {
    CollectTransitionReferences(stage->transitions, out);
  }
  else if (const auto* event = std::get_if<EventDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&event->script, ScriptDefinitionFamily, false});
  }
  else if (const auto* fieldWorld = std::get_if<FieldWorldDefinition>(&definition))
  {
    for (const FieldActorDefinition& actor : fieldWorld->actors)
      if (actor.interaction.has_value())
        out.push_back(ReferenceSite{&(*actor.interaction), EventDefinitionFamily, false});
    for (const FieldObjectDefinition& object : fieldWorld->objects)
      if (object.interaction.has_value())
        out.push_back(ReferenceSite{&(*object.interaction), EventDefinitionFamily, false});
  }
  else if (const auto* animation = std::get_if<PresentationAnimationDefinition>(&definition))
  {
    for (const PresentationAnimationFrame& frame : animation->frames)
      out.push_back(ReferenceSite{&frame.visual, PresentationVisualFamily, false});
  }
  else if (const auto* scene = std::get_if<PresentationSceneDefinition>(&definition))
  {
    for (const PresentationLayerDefinition& layer : scene->layers)
    {
      if (layer.visual.has_value())
        out.push_back(ReferenceSite{&(*layer.visual), PresentationVisualFamily, false});
      if (layer.animation.has_value())
        out.push_back(ReferenceSite{&(*layer.animation), PresentationAnimationFamily, false});
    }
  }
  else if (const auto* font = std::get_if<PresentationFontDefinition>(&definition))
  {
    if (font->fallback.has_value())
      out.push_back(ReferenceSite{&(*font->fallback), PresentationFontFamily, false});
  }
  else if (const auto* text = std::get_if<PresentationTextDefinition>(&definition))
  {
    if (text->font.has_value())
      out.push_back(ReferenceSite{&(*text->font), PresentationFontFamily, false});
  }
  else if (const auto* ui = std::get_if<PresentationUIDefinition>(&definition))
  {
    for (const PresentationUIElementDefinition& element : ui->elements)
    {
      if (element.text.has_value())
        out.push_back(ReferenceSite{&(*element.text), PresentationTextFamily, false});
      if (element.visual.has_value())
        out.push_back(ReferenceSite{&(*element.visual), PresentationVisualFamily, false});
    }
  }
  else if (const auto* cue = std::get_if<PresentationCueDefinition>(&definition))
  {
    for (const PresentationCueEntry& entry : cue->entries)
      if (entry.audio.has_value())
        out.push_back(ReferenceSite{&(*entry.audio), PresentationAudioFamily, false});
  }
  else if (const auto* battle = std::get_if<BattleProfileDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&battle->script, ScriptDefinitionFamily, false});
    for (const BattleEncounterDefinition& encounter : battle->encounters)
    {
      for (const BattleRewardDefinition& reward : encounter.rewards)
        out.push_back(ReferenceSite{&reward.counter, CampaignCounterFamily, false});
      for (const BattleConsequenceDefinition& consequence : encounter.consequences)
        out.push_back(ReferenceSite{&consequence.flag, CampaignFlagFamily, false});
    }
  }
  else if (const auto* show = std::get_if<PresentationShowDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&show->scene, PresentationSceneFamily, false});
    out.push_back(ReferenceSite{&show->ui, PresentationUIFamily, false});
    out.push_back(ReferenceSite{&show->cue, PresentationCueFamily, false});
    for (const ContentReference& textRef : show->texts)
      out.push_back(ReferenceSite{&textRef, PresentationTextFamily, false});
    if (show->font.has_value())
      out.push_back(ReferenceSite{&(*show->font), PresentationFontFamily, false});
  }
}

void CollectOperationReferences(const ContentOperation& operation, std::vector<ReferenceSite>& out)
{
  if (const auto* replacement = std::get_if<SyntheticOptionReplacement>(&operation.action))
  {
    if (replacement->trait.has_value())
      out.push_back(ReferenceSite{&(*replacement->trait), SyntheticTraitFamily, false});
  }
  else if (const auto* optionOverlay = std::get_if<SyntheticOptionOverlay>(&operation.action))
  {
    if (optionOverlay->setTrait.has_value())
      out.push_back(ReferenceSite{&(*optionOverlay->setTrait), SyntheticTraitFamily, false});
  }
  else if (const auto* campaign = std::get_if<CampaignDefinitionReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&campaign->bootstrap, CampaignBootstrapFamily, false});
  }
  else if (const auto* bootstrap = std::get_if<CampaignBootstrapReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&bootstrap->initialStage, CampaignStageFamily, false});
    if (bootstrap->fieldWorld.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->fieldWorld), FieldWorldFamily, false});
    if (bootstrap->presentation.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->presentation), PresentationShowFamily, false});
    for (const CampaignCounterInitial& entry : bootstrap->initialCounters)
      out.push_back(ReferenceSite{&entry.counter, CampaignCounterFamily, false});
    for (const CampaignFlagInitial& entry : bootstrap->initialFlags)
      out.push_back(ReferenceSite{&entry.flag, CampaignFlagFamily, false});
  }
  else if (const auto* stage = std::get_if<CampaignStageReplacement>(&operation.action))
  {
    CollectTransitionReferences(stage->transitions, out);
  }
  else if (const auto* stageOverlay = std::get_if<CampaignStageOverlay>(&operation.action))
  {
    if (stageOverlay->transitions.has_value())
      CollectTransitionReferences(*stageOverlay->transitions, out);
  }
  else if (const auto* event = std::get_if<EventDefinitionReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&event->script, ScriptDefinitionFamily, false});
  }
  else if (const auto* fieldWorld = std::get_if<FieldWorldReplacement>(&operation.action))
  {
    for (const FieldActorDefinition& actor : fieldWorld->world.actors)
      if (actor.interaction.has_value())
        out.push_back(ReferenceSite{&(*actor.interaction), EventDefinitionFamily, false});
    for (const FieldObjectDefinition& object : fieldWorld->world.objects)
      if (object.interaction.has_value())
        out.push_back(ReferenceSite{&(*object.interaction), EventDefinitionFamily, false});
  }
  else if (const auto* animationReplacement = std::get_if<PresentationAnimationReplacement>(&operation.action))
  {
    for (const PresentationAnimationFrame& frame : animationReplacement->animation.frames)
      out.push_back(ReferenceSite{&frame.visual, PresentationVisualFamily, false});
  }
  else if (const auto* sceneReplacement = std::get_if<PresentationSceneReplacement>(&operation.action))
  {
    for (const PresentationLayerDefinition& layer : sceneReplacement->scene.layers)
    {
      if (layer.visual.has_value())
        out.push_back(ReferenceSite{&(*layer.visual), PresentationVisualFamily, false});
      if (layer.animation.has_value())
        out.push_back(ReferenceSite{&(*layer.animation), PresentationAnimationFamily, false});
    }
  }
  else if (const auto* fontReplacement = std::get_if<PresentationFontReplacement>(&operation.action))
  {
    if (fontReplacement->font.fallback.has_value())
      out.push_back(ReferenceSite{&(*fontReplacement->font.fallback), PresentationFontFamily, false});
  }
  else if (const auto* textReplacement = std::get_if<PresentationTextReplacement>(&operation.action))
  {
    if (textReplacement->text.font.has_value())
      out.push_back(ReferenceSite{&(*textReplacement->text.font), PresentationFontFamily, false});
  }
  else if (const auto* uiReplacement = std::get_if<PresentationUIReplacement>(&operation.action))
  {
    for (const PresentationUIElementDefinition& element : uiReplacement->ui.elements)
    {
      if (element.text.has_value())
        out.push_back(ReferenceSite{&(*element.text), PresentationTextFamily, false});
      if (element.visual.has_value())
        out.push_back(ReferenceSite{&(*element.visual), PresentationVisualFamily, false});
    }
  }
  else if (const auto* cueReplacement = std::get_if<PresentationCueReplacement>(&operation.action))
  {
    for (const PresentationCueEntry& entry : cueReplacement->cue.entries)
      if (entry.audio.has_value())
        out.push_back(ReferenceSite{&(*entry.audio), PresentationAudioFamily, false});
  }
  else if (const auto* battleReplacement = std::get_if<BattleProfileReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&battleReplacement->profile.script, ScriptDefinitionFamily, false});
    for (const BattleEncounterDefinition& encounter : battleReplacement->profile.encounters)
    {
      for (const BattleRewardDefinition& reward : encounter.rewards)
        out.push_back(ReferenceSite{&reward.counter, CampaignCounterFamily, false});
      for (const BattleConsequenceDefinition& consequence : encounter.consequences)
        out.push_back(ReferenceSite{&consequence.flag, CampaignFlagFamily, false});
    }
  }
  else if (const auto* showReplacement = std::get_if<PresentationShowReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&showReplacement->show.scene, PresentationSceneFamily, false});
    out.push_back(ReferenceSite{&showReplacement->show.ui, PresentationUIFamily, false});
    out.push_back(ReferenceSite{&showReplacement->show.cue, PresentationCueFamily, false});
    for (const ContentReference& text : showReplacement->show.texts)
      out.push_back(ReferenceSite{&text, PresentationTextFamily, false});
    if (showReplacement->show.font.has_value())
      out.push_back(ReferenceSite{&(*showReplacement->show.font), PresentationFontFamily, false});
  }
}

CompositionHistoryOperation HistoryOperation(CompositionOperationKind kind) noexcept
{
  switch (kind)
  {
    case CompositionOperationKind::Replace:
      return CompositionHistoryOperation::Replace;
    case CompositionOperationKind::Overlay:
      return CompositionHistoryOperation::Overlay;
    case CompositionOperationKind::Disable:
      return CompositionHistoryOperation::Disable;
    case CompositionOperationKind::Remove:
      return CompositionHistoryOperation::Remove;
  }
  return CompositionHistoryOperation::Replace;
}

bool PackageOrdered(const ClosureMap& closures, const PackageID& first, const PackageID& second)
{
  const auto firstIterator = closures.find(first);
  if (firstIterator != closures.end() && firstIterator->second.contains(second))
    return true;
  const auto secondIterator = closures.find(second);
  return secondIterator != closures.end() && secondIterator->second.contains(first);
}

Core::Status ValidateReferenceSemantics(const ReferenceSite& site, const ContentID& holder,
                                        const ContentPackage& author, bool fromOperation, const BaseMap& baseMap,
                                        const ClosureMap& closures, const ContentLimits& limits)
{
  const auto subject = [&]() -> std::string
  {
    if (fromOperation)
    {
      return "Reference in operation by package '" + author.id.Value() + "' (contributor '" +
             author.contributor.Value() + "') on '" + holder.Canonical() + "'";
    }
    return "Reference from '" + holder.Canonical() + "' (package '" + author.id.Value() + "', contributor '" +
           author.contributor.Value() + "')";
  };

  const ContentReference& reference = *site.reference;
  if (!reference.expectedFamily.Valid() || reference.expectedFamily.Value().size() > limits.maxFamilyLength ||
      !reference.target.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Content reference has an invalid expected family or target identity");
  }
  if (reference.expectedFamily != reference.target.Family())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_family_mismatch",
                               subject() + " to '" + reference.target.Canonical() + "' expects family '" +
                                 reference.expectedFamily.Value() + "' but the target identity family is '" +
                                 reference.target.Family().Value() + "'");
  }
  if (!site.requiredFamily.empty() && reference.expectedFamily.Value() != site.requiredFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_family_mismatch",
                               subject() + " to '" + reference.target.Canonical() + "' declares family '" +
                                 reference.expectedFamily.Value() + "' but references of this field require family '" +
                                 std::string(site.requiredFamily) + "'");
  }
  if (site.stageOrOutcome)
  {
    const std::string_view family = reference.expectedFamily.Value();
    if (family != CampaignStageFamily && family != CampaignOutcomeFamily)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_family_mismatch",
                                 subject() + " to '" + reference.target.Canonical() +
                                   "' requires target family 'campaign.stage' or 'campaign.outcome'");
    }
  }
  const auto targetIterator = baseMap.find(reference.target);
  if (targetIterator == baseMap.end())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_unresolved",
                               subject() + " to '" + reference.target.Canonical() +
                                 "' cannot be resolved: target is not defined by any selected package");
  }
  const PackageID& ownerID = targetIterator->second.owner->id;
  const auto closureIterator = closures.find(author.id);
  const bool visible =
    ownerID == author.id || (closureIterator != closures.end() && closureIterator->second.contains(ownerID));
  if (!visible)
  {
    return Core::Status::Error(
      Core::ErrorCategory::Validation, "content.reference_not_visible",
      subject() + " to '" + reference.target.Canonical() + "' is not visible: target is owned by package '" +
        ownerID.Value() + "' which is not package '" + author.id.Value() + "' or one of its declared dependencies");
  }
  return Core::Status::Ok();
}

} // namespace

Core::Status ResolveContent(const PackageCatalog& catalog, const ContentProfile& profile,
                            std::shared_ptr<const ResolvedContent>& out, const ResolutionOptions& options)
{
  const ContentLimits& limits = options.limits;
  if (!Detail::ValidProfileName(profile.name, limits))
  {
    return Core::Status::Error(
      Core::ErrorCategory::Validation, "content.invalid_profile",
      "Invalid resolution profile name '" + Detail::DiagnosticExcerpt(profile.name) +
        "': expected a lowercase ASCII letter followed by lowercase letters, digits, '_', '-' or '.', within " +
        std::to_string(limits.maxProfileNameLength) + " bytes");
  }

  std::vector<PackageID> roots = profile.packages;
  for (const PackageID& root : roots)
  {
    if (!root.Valid())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_profile",
                                 "Profile '" + profile.name + "' contains an invalid package identifier");
    }
  }
  std::sort(roots.begin(), roots.end());
  for (std::size_t index = 1; index < roots.size(); ++index)
  {
    if (roots[index - 1] == roots[index])
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_profile",
                                 "Profile '" + profile.name + "' lists package '" + roots[index].Value() +
                                   "' more than once");
    }
  }

  enum class VisitState : std::uint8_t
  {
    Visiting,
    Done,
  };

  std::map<PackageID, VisitState> visitState;
  std::vector<PackageID> stack;
  std::vector<const ContentPackage*> order;
  std::size_t visitedCount = 0;

  std::function<Core::Status(const PackageID&)> visit = [&](const PackageID& packageID) -> Core::Status
  {
    const auto stateIterator = visitState.find(packageID);
    if (stateIterator != visitState.end())
    {
      if (stateIterator->second == VisitState::Done)
        return Core::Status::Ok();
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.dependency_cycle",
                                 "Dependency cycle detected at package '" + packageID.Value() + "'");
    }

    const ContentPackage* package = catalog.Find(packageID);
    if (package == nullptr)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing_dependency",
                                 "Package '" + packageID.Value() + "' is not present in the catalog");
    }
    if (visitedCount >= limits.maxPackages)
    {
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                 "Resolution exceeds selected package limit of " + std::to_string(limits.maxPackages));
    }
    ++visitedCount;
    const Core::Status packageValidation = ValidatePackage(*package, limits);
    if (!packageValidation)
      return packageValidation;

    visitState.emplace(packageID, VisitState::Visiting);
    stack.push_back(packageID);

    std::vector<PackageDependency> dependencies = package->dependencies;
    std::sort(dependencies.begin(), dependencies.end(),
              [](const PackageDependency& first, const PackageDependency& second) { return first.id < second.id; });
    for (const PackageDependency& dependency : dependencies)
    {
      const ContentPackage* target = catalog.Find(dependency.id);
      if (target == nullptr)
      {
        if (dependency.optional)
          continue;
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing_dependency",
                                   "Package '" + package->id.Value() + "' (contributor '" +
                                     package->contributor.Value() + "') requires dependency '" + dependency.id.Value() +
                                     "' satisfying '" + dependency.constraint.Canonical() +
                                     "' but the catalog has no such package");
      }
      if (!dependency.constraint.Matches(target->version))
      {
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.dependency_version_mismatch",
          "Package '" + package->id.Value() + "' (contributor '" + package->contributor.Value() + "') requires " +
            (dependency.optional ? "optional " : "") + "dependency '" + dependency.id.Value() + "' satisfying '" +
            dependency.constraint.Canonical() + "' but the available version is '" + target->version.Canonical() + "'");
      }
      const auto targetState = visitState.find(dependency.id);
      if (targetState != visitState.end() && targetState->second == VisitState::Visiting)
      {
        std::string cycle;
        const auto position = std::find(stack.begin(), stack.end(), dependency.id);
        for (auto iterator = position; iterator != stack.end(); ++iterator)
        {
          cycle += iterator->Value();
          cycle += " -> ";
        }
        cycle += dependency.id.Value();
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.dependency_cycle",
                                   "Dependency cycle detected: " + cycle);
      }
      const Core::Status dependencyStatus = visit(dependency.id);
      if (!dependencyStatus)
        return dependencyStatus;
    }

    stack.pop_back();
    visitState[packageID] = VisitState::Done;
    order.push_back(package);
    return Core::Status::Ok();
  };

  for (const PackageID& root : roots)
  {
    if (catalog.Find(root) == nullptr)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.missing_dependency",
                                 "Selected package '" + root.Value() + "' is not present in the catalog");
    }
    const Core::Status rootStatus = visit(root);
    if (!rootStatus)
      return rootStatus;
  }

  std::vector<const ContentPackage*> sortedPackages = order;
  std::sort(sortedPackages.begin(), sortedPackages.end(),
            [](const ContentPackage* first, const ContentPackage* second) { return first->id < second->id; });

  std::map<ContentNamespace, const ContentPackage*> namespaceOwners;
  for (const ContentPackage* package : sortedPackages)
  {
    std::vector<ContentNamespace> namespaces = package->ownedNamespaces;
    std::sort(namespaces.begin(), namespaces.end());
    for (const ContentNamespace& nameSpace : namespaces)
    {
      const auto [iterator, inserted] = namespaceOwners.emplace(nameSpace, package);
      if (!inserted)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.namespace_conflict",
                                   "Namespace '" + nameSpace.Value() + "' is owned by both package '" +
                                     iterator->second->id.Value() + "' (contributor '" +
                                     iterator->second->contributor.Value() + "') and package '" + package->id.Value() +
                                     "' (contributor '" + package->contributor.Value() + "')");
      }
    }
  }

  std::vector<BaseEntry> baseEntries;
  for (const ContentPackage* package : sortedPackages)
    for (const ContentDefinition& definition : package->definitions)
      baseEntries.push_back(BaseEntry{&definition, package});
  std::sort(baseEntries.begin(), baseEntries.end(),
            [](const BaseEntry& first, const BaseEntry& second)
            {
              const ContentID& firstID = DefinitionID(*first.definition);
              const ContentID& secondID = DefinitionID(*second.definition);
              if (firstID != secondID)
                return firstID < secondID;
              return first.owner->id < second.owner->id;
            });
  if (baseEntries.size() > limits.maxTotalDefinitions)
  {
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                               "Resolution exceeds total definition limit of " +
                                 std::to_string(limits.maxTotalDefinitions));
  }
  for (std::size_t index = 1; index < baseEntries.size(); ++index)
  {
    const ContentID& firstID = DefinitionID(*baseEntries[index - 1].definition);
    const ContentID& secondID = DefinitionID(*baseEntries[index].definition);
    if (firstID == secondID)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_definition",
                                 "Content identity '" + secondID.Canonical() + "' is defined by both package '" +
                                   baseEntries[index - 1].owner->id.Value() + "' (contributor '" +
                                   baseEntries[index - 1].owner->contributor.Value() + "') and package '" +
                                   baseEntries[index].owner->id.Value() + "' (contributor '" +
                                   baseEntries[index].owner->contributor.Value() + "')");
    }
  }

  BaseMap baseMap;
  for (const BaseEntry& entry : baseEntries)
    baseMap.emplace(DefinitionID(*entry.definition), entry);

  std::size_t totalReferences = 0;
  std::vector<ReferenceSite> sites;
  for (const BaseEntry& entry : baseEntries)
  {
    sites.clear();
    CollectDefinitionReferences(*entry.definition, sites);
    for (std::size_t referenceCount = 0; referenceCount < sites.size(); ++referenceCount)
    {
      if (totalReferences >= limits.maxTotalReferences)
      {
        return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                   "Resolution exceeds content reference limit of " +
                                     std::to_string(limits.maxTotalReferences));
      }
      ++totalReferences;
    }
  }
  for (const ContentPackage* package : order)
  {
    for (const ContentOperation& operation : package->operations)
    {
      sites.clear();
      CollectOperationReferences(operation, sites);
      for (std::size_t referenceCount = 0; referenceCount < sites.size(); ++referenceCount)
      {
        if (totalReferences >= limits.maxTotalReferences)
        {
          return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                     "Resolution exceeds content reference limit of " +
                                       std::to_string(limits.maxTotalReferences));
        }
        ++totalReferences;
      }
    }
  }

  ClosureMap closures;
  std::function<const std::set<PackageID>&(const PackageID&)> closureOf =
    [&](const PackageID& packageID) -> const std::set<PackageID>&
  {
    const auto existing = closures.find(packageID);
    if (existing != closures.end())
      return existing->second;
    auto [iterator, inserted] = closures.emplace(packageID, std::set<PackageID>{});
    (void)inserted;
    const ContentPackage* package = catalog.Find(packageID);
    if (package == nullptr)
      return iterator->second;
    for (const PackageDependency& dependency : package->dependencies)
    {
      if (catalog.Find(dependency.id) == nullptr)
        continue;
      iterator->second.insert(dependency.id);
      const std::set<PackageID>& transitive = closureOf(dependency.id);
      iterator->second.insert(transitive.begin(), transitive.end());
    }
    return iterator->second;
  };
  for (const ContentPackage* package : order)
    static_cast<void>(closureOf(package->id));

  for (const BaseEntry& entry : baseEntries)
  {
    const ContentID& id = DefinitionID(*entry.definition);
    sites.clear();
    CollectDefinitionReferences(*entry.definition, sites);
    for (const ReferenceSite& site : sites)
    {
      const Core::Status referenceStatus =
        ValidateReferenceSemantics(site, id, *entry.owner, false, baseMap, closures, limits);
      if (!referenceStatus)
        return referenceStatus;
    }
  }

  std::map<ContentID, std::vector<Modifier>> modifiers;
  for (const ContentPackage* package : order)
  {
    std::vector<const ContentOperation*> operations;
    operations.reserve(package->operations.size());
    for (const ContentOperation& operation : package->operations)
      operations.push_back(&operation);
    std::sort(operations.begin(), operations.end(), [](const ContentOperation* first, const ContentOperation* second)
              { return first->target < second->target; });
    for (const ContentOperation* operation : operations)
    {
      if (!operation->target.Valid())
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                                   "Package '" + package->id.Value() +
                                     "' declares an operation with an invalid target identity");
      }
      const auto targetIterator = baseMap.find(operation->target);
      if (targetIterator == baseMap.end())
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.operation_target_missing",
                                   "Package '" + package->id.Value() + "' (contributor '" +
                                     package->contributor.Value() + "') operation '" +
                                     ToString(OperationKind(operation->action)) +
                                     "' targets unknown content identity '" + operation->target.Canonical() + "'");
      }
      const BaseEntry& target = targetIterator->second;
      if (target.owner->id == package->id)
      {
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.composition_conflict",
          "Package '" + package->id.Value() + "' (contributor '" + package->contributor.Value() +
            "') cannot apply operation '" + ToString(OperationKind(operation->action)) + "' to its own definition '" +
            operation->target.Canonical() + "'; composition must target a visible dependency definition");
      }
      const std::set<PackageID>& closure = closureOf(package->id);
      if (!closure.contains(target.owner->id))
      {
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.operation_not_visible",
          "Package '" + package->id.Value() + "' (contributor '" + package->contributor.Value() + "') operation '" +
            ToString(OperationKind(operation->action)) + "' targets '" + operation->target.Canonical() +
            "' owned by package '" + target.owner->id.Value() + "' which is not visible through declared dependencies");
      }
      const std::string_view expectedFamily = ActionFamilyName(operation->action);
      const std::string_view targetFamily = DefinitionFamilyName(*target.definition);
      if (!expectedFamily.empty() && expectedFamily != targetFamily)
      {
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.operation_family_mismatch",
          "Package '" + package->id.Value() + "' operation '" + ToString(OperationKind(operation->action)) + "' on '" +
            operation->target.Canonical() + "' supplies family '" + std::string(expectedFamily) +
            "' but the target definition family is '" + std::string(targetFamily) + "'");
      }
      sites.clear();
      CollectOperationReferences(*operation, sites);
      for (const ReferenceSite& site : sites)
      {
        const Core::Status referenceStatus =
          ValidateReferenceSemantics(site, operation->target, *package, true, baseMap, closures, limits);
        if (!referenceStatus)
          return referenceStatus;
      }
      modifiers[operation->target].push_back(Modifier{package, operation});
    }
  }

  for (const auto& [target, entries] : modifiers)
  {
    for (std::size_t first = 0; first < entries.size(); ++first)
    {
      for (std::size_t second = first + 1u; second < entries.size(); ++second)
      {
        if (PackageOrdered(closures, entries[first].package->id, entries[second].package->id))
          continue;
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.composition_conflict",
          "Composition conflict on '" + target.Canonical() + "': package '" + entries[first].package->id.Value() +
            "' (contributor '" + entries[first].package->contributor.Value() + "', operation '" +
            ToString(OperationKind(entries[first].operation->action)) + "') and package '" +
            entries[second].package->id.Value() + "' (contributor '" + entries[second].package->contributor.Value() +
            "', operation '" + ToString(OperationKind(entries[second].operation->action)) +
            "') are not ordered by a dependency relationship");
      }
    }
  }

  std::map<ContentID, WorkingRecord> working;
  for (const BaseEntry& entry : baseEntries)
  {
    if (limits.maxHistoryEntriesPerDefinition == 0u)
    {
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                 "Composition history for '" + DefinitionID(*entry.definition).Canonical() +
                                   "' exceeds the configured limit of 0 entries; the base add requires one entry");
    }
    WorkingRecord record;
    record.definition = *entry.definition;
    record.status = DefinitionStatus::Resolved;
    record.history.push_back(CompositionHistoryEntry{entry.owner->contributor, entry.owner->id, entry.owner->version,
                                                     CompositionHistoryOperation::Add});
    working.emplace(DefinitionID(*entry.definition), std::move(record));
  }

  for (const ContentPackage* package : order)
  {
    std::vector<const ContentOperation*> operations;
    operations.reserve(package->operations.size());
    for (const ContentOperation& operation : package->operations)
      operations.push_back(&operation);
    std::sort(operations.begin(), operations.end(), [](const ContentOperation* first, const ContentOperation* second)
              { return first->target < second->target; });
    for (const ContentOperation* operation : operations)
    {
      WorkingRecord& record = working.find(operation->target)->second;
      if (record.status != DefinitionStatus::Resolved)
      {
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.operation_target_unavailable",
          "Package '" + package->id.Value() + "' (contributor '" + package->contributor.Value() + "') operation '" +
            ToString(OperationKind(operation->action)) + "' cannot target '" + operation->target.Canonical() +
            "' because the target is already " + ToString(record.status) + " by composition history");
      }
      if (record.history.size() >= limits.maxHistoryEntriesPerDefinition)
      {
        return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                   "Composition history for '" + operation->target.Canonical() +
                                     "' exceeds the configured limit of " +
                                     std::to_string(limits.maxHistoryEntriesPerDefinition) + " entries");
      }

      bool compatible = true;
      if (const auto* traitReplacement = std::get_if<SyntheticTraitReplacement>(&operation->action))
      {
        auto* current = std::get_if<SyntheticTraitDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = traitReplacement->label;
          current->magnitude = traitReplacement->magnitude;
        }
      }
      else if (const auto* optionReplacement = std::get_if<SyntheticOptionReplacement>(&operation->action))
      {
        auto* current = std::get_if<SyntheticOptionDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = optionReplacement->label;
          current->value = optionReplacement->value;
          current->trait = optionReplacement->trait;
        }
      }
      else if (const auto* traitOverlay = std::get_if<SyntheticTraitOverlay>(&operation->action))
      {
        auto* current = std::get_if<SyntheticTraitDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (traitOverlay->label.has_value())
            current->label = *traitOverlay->label;
          if (traitOverlay->magnitude.has_value())
            current->magnitude = *traitOverlay->magnitude;
        }
      }
      else if (const auto* optionOverlay = std::get_if<SyntheticOptionOverlay>(&operation->action))
      {
        auto* current = std::get_if<SyntheticOptionDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (optionOverlay->label.has_value())
            current->label = *optionOverlay->label;
          if (optionOverlay->value.has_value())
            current->value = *optionOverlay->value;
          if (optionOverlay->clearTrait)
            current->trait.reset();
          else if (optionOverlay->setTrait.has_value())
            current->trait = optionOverlay->setTrait;
        }
      }
      else if (const auto* campaignReplacement = std::get_if<CampaignDefinitionReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = campaignReplacement->label;
          current->description = campaignReplacement->description;
          current->profileName = campaignReplacement->profileName;
          current->rootPackages = campaignReplacement->rootPackages;
          current->bootstrap = campaignReplacement->bootstrap;
        }
      }
      else if (const auto* bootstrapReplacement = std::get_if<CampaignBootstrapReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignBootstrapDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = bootstrapReplacement->label;
          current->initialStage = bootstrapReplacement->initialStage;
          current->fieldWorld = bootstrapReplacement->fieldWorld;
          current->presentation = bootstrapReplacement->presentation;
          current->initialCounters = bootstrapReplacement->initialCounters;
          current->initialFlags = bootstrapReplacement->initialFlags;
        }
      }
      else if (const auto* counterReplacement = std::get_if<CampaignCounterReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignCounterDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = counterReplacement->label;
          current->minimum = counterReplacement->minimum;
          current->maximum = counterReplacement->maximum;
          current->initialValue = counterReplacement->initialValue;
        }
      }
      else if (const auto* flagReplacement = std::get_if<CampaignFlagReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignFlagDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
          current->label = flagReplacement->label;
      }
      else if (const auto* stageReplacement = std::get_if<CampaignStageReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignStageDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = stageReplacement->label;
          current->description = stageReplacement->description;
          current->transitions = stageReplacement->transitions;
        }
      }
      else if (const auto* outcomeReplacement = std::get_if<CampaignOutcomeReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignOutcomeDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = outcomeReplacement->label;
          current->description = outcomeReplacement->description;
          current->success = outcomeReplacement->success;
        }
      }
      else if (const auto* stageOverlay = std::get_if<CampaignStageOverlay>(&operation->action))
      {
        auto* current = std::get_if<CampaignStageDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (stageOverlay->label.has_value())
            current->label = *stageOverlay->label;
          if (stageOverlay->description.has_value())
            current->description = *stageOverlay->description;
          if (stageOverlay->transitions.has_value())
            current->transitions = *stageOverlay->transitions;
        }
      }
      else if (const auto* outcomeOverlay = std::get_if<CampaignOutcomeOverlay>(&operation->action))
      {
        auto* current = std::get_if<CampaignOutcomeDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (outcomeOverlay->label.has_value())
            current->label = *outcomeOverlay->label;
          if (outcomeOverlay->description.has_value())
            current->description = *outcomeOverlay->description;
          if (outcomeOverlay->success.has_value())
            current->success = *outcomeOverlay->success;
        }
      }
      else if (const auto* scriptReplacement = std::get_if<ScriptDefinitionReplacement>(&operation->action))
      {
        auto* current = std::get_if<ScriptDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = scriptReplacement->label;
          current->description = scriptReplacement->description;
          current->source = scriptReplacement->source;
          current->entry = scriptReplacement->entry;
          current->hostAPIVersion = scriptReplacement->hostAPIVersion;
          current->requestedCapabilities = scriptReplacement->requestedCapabilities;
        }
      }
      else if (const auto* eventReplacement = std::get_if<EventDefinitionReplacement>(&operation->action))
      {
        auto* current = std::get_if<EventDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = eventReplacement->label;
          current->description = eventReplacement->description;
          current->trigger = eventReplacement->trigger;
          current->context = eventReplacement->context;
          current->script = eventReplacement->script;
        }
      }
      else if (const auto* fieldReplacement = std::get_if<FieldWorldReplacement>(&operation->action))
      {
        auto* current = std::get_if<FieldWorldDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = fieldReplacement->world;
          current->id = id;
        }
      }
      else if (const auto* visualReplacement = std::get_if<PresentationVisualReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationVisualDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = visualReplacement->visual;
          current->id = id;
        }
      }
      else if (const auto* animationReplacement = std::get_if<PresentationAnimationReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationAnimationDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = animationReplacement->animation;
          current->id = id;
        }
      }
      else if (const auto* sceneReplacement = std::get_if<PresentationSceneReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationSceneDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = sceneReplacement->scene;
          current->id = id;
        }
      }
      else if (const auto* fontReplacement = std::get_if<PresentationFontReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationFontDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = fontReplacement->font;
          current->id = id;
        }
      }
      else if (const auto* textReplacement = std::get_if<PresentationTextReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationTextDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = textReplacement->text;
          current->id = id;
        }
      }
      else if (const auto* uiReplacement = std::get_if<PresentationUIReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationUIDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = uiReplacement->ui;
          current->id = id;
        }
      }
      else if (const auto* audioReplacement = std::get_if<PresentationAudioReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationAudioDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = audioReplacement->audio;
          current->id = id;
        }
      }
      else if (const auto* cueReplacement = std::get_if<PresentationCueReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationCueDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = cueReplacement->cue;
          current->id = id;
        }
      }
      else if (const auto* showReplacement = std::get_if<PresentationShowReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationShowDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = showReplacement->show;
          current->id = id;
        }
      }
      else if (const auto* battleReplacement = std::get_if<BattleProfileReplacement>(&operation->action))
      {
        auto* current = std::get_if<BattleProfileDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentID id = current->id;
          *current = battleReplacement->profile;
          current->id = id;
        }
      }
      else if (std::holds_alternative<DisableOperation>(operation->action))
      {
        record.status = DefinitionStatus::Disabled;
      }
      else
      {
        record.status = DefinitionStatus::Removed;
      }
      if (!compatible)
      {
        return Core::Status::Error(
          Core::ErrorCategory::Validation, "content.operation_family_mismatch",
          "Package '" + package->id.Value() + "' operation '" + ToString(OperationKind(operation->action)) + "' on '" +
            operation->target.Canonical() + "' does not match the current definition family '" +
            std::string(DefinitionFamilyName(record.definition)) + "'");
      }
      record.history.push_back(CompositionHistoryEntry{package->contributor, package->id, package->version,
                                                       HistoryOperation(OperationKind(operation->action))});
    }
  }

  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::Resolved)
      continue;
    sites.clear();
    CollectDefinitionReferences(record.definition, sites);
    for (const ReferenceSite& site : sites)
    {
      const ContentID& targetID = site.reference->target;
      const auto targetIterator = working.find(targetID);
      if (targetIterator == working.end())
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_unresolved",
                                   "Resolved definition '" + id.Canonical() + "' references '" + targetID.Canonical() +
                                     "' which is not defined");
      }
      if (targetIterator->second.status == DefinitionStatus::Disabled)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_disabled",
                                   "Resolved definition '" + id.Canonical() + "' references '" + targetID.Canonical() +
                                     "' which was disabled by composition");
      }
      if (targetIterator->second.status == DefinitionStatus::Removed)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.reference_removed",
                                   "Resolved definition '" + id.Canonical() + "' references '" + targetID.Canonical() +
                                     "' which was removed by composition");
      }
    }
  }

  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::Resolved)
      continue;
    const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&record.definition);
    if (bootstrap == nullptr)
      continue;
    for (const CampaignCounterInitial& entry : bootstrap->initialCounters)
    {
      const auto targetIterator = working.find(entry.counter.target);
      if (targetIterator == working.end())
        continue;
      const auto* counter = std::get_if<CampaignCounterDefinition>(&targetIterator->second.definition);
      if (counter == nullptr)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                                   "Bootstrap '" + id.Canonical() + "' initial counter '" +
                                     entry.counter.target.Canonical() + "' does not resolve to a campaign counter");
      }
      if (entry.value < counter->minimum || entry.value > counter->maximum)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                                   "Bootstrap '" + id.Canonical() + "' initial value " + std::to_string(entry.value) +
                                     " is outside the range of counter '" + entry.counter.target.Canonical() + "'");
      }
    }
  }

  std::map<std::string, ContentID> resolvedTriggers;
  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::Resolved)
      continue;
    const auto* event = std::get_if<EventDefinition>(&record.definition);
    if (event == nullptr)
      continue;
    const auto [existing, inserted] = resolvedTriggers.emplace(event->trigger, id);
    if (!inserted)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_event_trigger",
                                 "Resolved event definitions '" + existing->second.Canonical() + "' and '" +
                                   id.Canonical() + "' share trigger '" + event->trigger + "'");
    }
  }

  std::map<std::string, ContentID> resolvedTextKeys;
  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::Resolved)
      continue;
    const auto* text = std::get_if<PresentationTextDefinition>(&record.definition);
    if (text == nullptr)
      continue;
    const auto [existing, inserted] = resolvedTextKeys.emplace(text->key, id);
    if (!inserted)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_presentation_text_key",
                                 "Resolved presentation text definitions '" + existing->second.Canonical() + "' and '" +
                                   id.Canonical() + "' share message key '" + text->key + "'");
    }
  }

  std::vector<ResolvedPackageRecord> packageRecords;
  packageRecords.reserve(order.size());
  for (const ContentPackage* package : order)
  {
    ResolvedPackageRecord record;
    record.id = package->id;
    record.version = package->version;
    record.contributor = package->contributor;
    record.ownedNamespaces = package->ownedNamespaces;
    std::sort(record.ownedNamespaces.begin(), record.ownedNamespaces.end());
    std::vector<PackageDependency> dependencies = package->dependencies;
    std::sort(dependencies.begin(), dependencies.end(),
              [](const PackageDependency& first, const PackageDependency& second) { return first.id < second.id; });
    record.dependencies.reserve(dependencies.size());
    for (const PackageDependency& dependency : dependencies)
    {
      record.dependencies.push_back(ResolvedDependencyRecord{dependency.id, dependency.constraint, dependency.optional,
                                                             catalog.Find(dependency.id) != nullptr});
    }
    record.sourceOrigin = package->sourceOrigin;
    packageRecords.push_back(std::move(record));
  }

  std::vector<ResolvedDefinition> resolvedDefinitions;
  std::vector<DefinitionProvenance> provenanceRecords;
  resolvedDefinitions.reserve(working.size());
  provenanceRecords.reserve(working.size());
  for (const auto& [id, record] : working)
  {
    provenanceRecords.push_back(DefinitionProvenance{id, record.status, record.history});
    if (record.status == DefinitionStatus::Resolved)
      resolvedDefinitions.push_back(ResolvedDefinition{record.definition, record.history});
  }

  std::string semanticText;
  semanticText += "ct-content-semantic-v1\n";
  semanticText += "definitions=" + std::to_string(resolvedDefinitions.size()) + "\n";
  for (const ResolvedDefinition& definition : resolvedDefinitions)
    AppendDefinitionLine(semanticText, definition.definition);

  std::string provenanceText;
  provenanceText += "ct-content-trace-v1\n";
  provenanceText += "profile=";
  Core::AppendCanonicalText(provenanceText, profile.name);
  provenanceText += "\n";
  provenanceText += "packages=" + std::to_string(packageRecords.size()) + "\n";
  for (const ResolvedPackageRecord& package : packageRecords)
  {
    provenanceText += "package id=";
    Core::AppendCanonicalText(provenanceText, package.id.Value());
    provenanceText += " version=";
    Core::AppendCanonicalText(provenanceText, package.version.Canonical());
    provenanceText += " contributor=";
    Core::AppendCanonicalText(provenanceText, package.contributor.Value());
    provenanceText += " namespaces=";
    for (std::size_t index = 0; index < package.ownedNamespaces.size(); ++index)
    {
      if (index != 0u)
        provenanceText += ',';
      Core::AppendCanonicalText(provenanceText, package.ownedNamespaces[index].Value());
    }
    provenanceText += " origin=";
    if (package.sourceOrigin.has_value())
    {
      Core::AppendCanonicalText(provenanceText, package.sourceOrigin->kind);
      provenanceText += ':';
      Core::AppendCanonicalText(provenanceText, package.sourceOrigin->locator);
    }
    else
    {
      provenanceText += "none";
    }
    provenanceText += "\n";
    for (const ResolvedDependencyRecord& dependency : package.dependencies)
    {
      provenanceText += "dependency package=";
      Core::AppendCanonicalText(provenanceText, package.id.Value());
      provenanceText += " target=";
      Core::AppendCanonicalText(provenanceText, dependency.id.Value());
      provenanceText += " constraint=";
      Core::AppendCanonicalText(provenanceText, dependency.constraint.Canonical());
      provenanceText += " optional=";
      provenanceText += dependency.optional ? "1" : "0";
      provenanceText += " selected=";
      provenanceText += dependency.selected ? "1" : "0";
      provenanceText += "\n";
    }
  }
  provenanceText += "definitions=" + std::to_string(resolvedDefinitions.size()) + "\n";
  for (const ResolvedDefinition& definition : resolvedDefinitions)
    AppendDefinitionLine(provenanceText, definition.definition);
  provenanceText += "composition=" + std::to_string(provenanceRecords.size()) + "\n";
  for (const DefinitionProvenance& record : provenanceRecords)
  {
    provenanceText += "composition id=";
    Core::AppendCanonicalText(provenanceText, record.id.Canonical());
    provenanceText += " status=";
    provenanceText += ToString(record.status);
    provenanceText += "\n";
    for (std::size_t index = 0; index < record.history.size(); ++index)
    {
      const CompositionHistoryEntry& entry = record.history[index];
      provenanceText += "history id=";
      Core::AppendCanonicalText(provenanceText, record.id.Canonical());
      provenanceText += " index=" + std::to_string(index);
      provenanceText += " contributor=";
      Core::AppendCanonicalText(provenanceText, entry.contributor.Value());
      provenanceText += " package=";
      Core::AppendCanonicalText(provenanceText, entry.package.Value());
      provenanceText += " version=";
      Core::AppendCanonicalText(provenanceText, entry.version.Canonical());
      provenanceText += " operation=";
      provenanceText += ToString(entry.operation);
      provenanceText += "\n";
    }
  }

  auto result = std::shared_ptr<const ResolvedContent>(
    new ResolvedContent(profile.name, std::move(packageRecords), std::move(resolvedDefinitions),
                        std::move(provenanceRecords), std::move(semanticText), std::move(provenanceText)));
  out = std::move(result);
  return Core::Status::Ok();
}

} // namespace CT::Content
