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

namespace ct::content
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
  DefinitionStatus status{DefinitionStatus::resolved};
  std::vector<CompositionHistoryEntry> history{};
};

struct ReferenceSite final
{
  const ContentReference* reference{nullptr};
  std::string_view required_family{};
  bool stage_or_outcome{false};
};

using BaseMap = std::map<ContentId, BaseEntry>;
using ClosureMap = std::map<PackageId, std::set<PackageId>>;

void append_reference(std::string& out, const ContentReference& reference)
{
  out += reference.expected_family.value();
  out += '@';
  out += reference.target.canonical();
}

void append_synthetic_definition_line(std::string& out, const SyntheticDefinition& definition)
{
  out += "definition id=";
  out += definition_id(definition).canonical();
  out += " family=";
  out += synthetic_family_name(definition);
  if (const auto* trait = std::get_if<SyntheticTraitDefinition>(&definition))
  {
    out += " payload=trait label=";
    core::append_canonical_text(out, trait->label);
    out += " magnitude=";
    out += std::to_string(trait->magnitude);
  }
  else
  {
    const auto& option = std::get<SyntheticOptionDefinition>(definition);
    out += " payload=option label=";
    core::append_canonical_text(out, option.label);
    out += " value=";
    out += std::to_string(option.value);
    out += " trait=";
    if (option.trait.has_value())
      append_reference(out, *option.trait);
    else
      out += "none";
  }
  out += '\n';
}

std::vector<CampaignCondition> sorted_conditions(const std::vector<CampaignCondition>& conditions)
{
  std::vector<CampaignCondition> sorted = conditions;
  std::sort(sorted.begin(), sorted.end(),
            [](const CampaignCondition& first, const CampaignCondition& second)
            {
              const std::string_view first_kind = to_string(first.kind);
              const std::string_view second_kind = to_string(second.kind);
              return std::tie(first_kind, first.target.target, first.value) <
                     std::tie(second_kind, second.target.target, second.value);
            });
  return sorted;
}

void append_campaign_stage_records(std::string& out, const ContentId& stage_id, const CampaignStageDefinition& stage)
{
  std::vector<CampaignTransition> transitions = stage.transitions;
  std::sort(transitions.begin(), transitions.end(),
            [](const CampaignTransition& first, const CampaignTransition& second)
            { return first.input < second.input; });
  for (const CampaignTransition& transition : transitions)
  {
    out += "stage_transition stage=";
    core::append_canonical_text(out, stage_id.canonical());
    out += " input=";
    core::append_canonical_text(out, transition.input);
    out += " target=";
    append_reference(out, transition.target);
    out += " conditions=";
    out += std::to_string(transition.conditions.size());
    out += " effects=";
    out += std::to_string(transition.effects.size());
    out += '\n';
    const std::vector<CampaignCondition> conditions = sorted_conditions(transition.conditions);
    for (std::size_t index = 0; index < conditions.size(); ++index)
    {
      out += "stage_condition stage=";
      core::append_canonical_text(out, stage_id.canonical());
      out += " input=";
      core::append_canonical_text(out, transition.input);
      out += " index=";
      out += std::to_string(index);
      out += " kind=";
      out += to_string(conditions[index].kind);
      out += " target=";
      append_reference(out, conditions[index].target);
      out += " value=";
      out += std::to_string(conditions[index].value);
      out += '\n';
    }
    for (std::size_t index = 0; index < transition.effects.size(); ++index)
    {
      out += "stage_effect stage=";
      core::append_canonical_text(out, stage_id.canonical());
      out += " input=";
      core::append_canonical_text(out, transition.input);
      out += " index=";
      out += std::to_string(index);
      out += " kind=";
      out += to_string(transition.effects[index].kind);
      out += " target=";
      append_reference(out, transition.effects[index].target);
      out += " value=";
      out += std::to_string(transition.effects[index].value);
      out += '\n';
    }
  }
}

void append_field_world_definition(std::string& out, const ContentId& id, const FieldWorldDefinition& source)
{
  FieldWorldDefinition world = source;
  normalize_field_world_definition(world);
  out += " payload=field_world label=";
  core::append_canonical_text(out, world.label);
  out += " description=";
  core::append_canonical_text(out, world.description);
  out += " start_place=";
  core::append_canonical_text(out, world.start_place);
  out += " start_x=";
  out += std::to_string(world.start_x);
  out += " start_y=";
  out += std::to_string(world.start_y);
  out += " leader=";
  core::append_canonical_text(out, world.leader);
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
    core::append_canonical_text(out, id.canonical());
    out += " name=";
    core::append_canonical_text(out, map.name);
    out += " label=";
    core::append_canonical_text(out, map.label);
    out += " width=";
    out += std::to_string(map.width);
    out += " height=";
    out += std::to_string(map.height);
    out += '\n';
    for (std::size_t row_index = 0; row_index < map.rows.size(); ++row_index)
    {
      out += "field_row world=";
      core::append_canonical_text(out, id.canonical());
      out += " map=";
      core::append_canonical_text(out, map.name);
      out += " index=";
      out += std::to_string(row_index);
      out += " row=";
      core::append_canonical_text(out, map.rows[row_index]);
      out += '\n';
    }
  }
  for (const FieldPlaceDefinition& place : world.places)
  {
    out += "field_place world=";
    core::append_canonical_text(out, id.canonical());
    out += " name=";
    core::append_canonical_text(out, place.name);
    out += " label=";
    core::append_canonical_text(out, place.label);
    out += " map=";
    core::append_canonical_text(out, place.map);
    out += " connections=";
    out += std::to_string(place.connections.size());
    out += '\n';
    for (const FieldConnection& connection : place.connections)
    {
      out += "field_connection world=";
      core::append_canonical_text(out, id.canonical());
      out += " place=";
      core::append_canonical_text(out, place.name);
      out += " from_x=";
      out += std::to_string(connection.from_x);
      out += " from_y=";
      out += std::to_string(connection.from_y);
      out += " target=";
      core::append_canonical_text(out, connection.target_place);
      out += " to_x=";
      out += std::to_string(connection.to_x);
      out += " to_y=";
      out += std::to_string(connection.to_y);
      out += '\n';
    }
  }
  for (const FieldActorDefinition& actor : world.actors)
  {
    out += "field_actor world=";
    core::append_canonical_text(out, id.canonical());
    out += " name=";
    core::append_canonical_text(out, actor.name);
    out += " label=";
    core::append_canonical_text(out, actor.label);
    out += " role=";
    core::append_canonical_text(out, to_string(actor.role));
    out += " persistent=";
    out += actor.persistent ? "1" : "0";
    out += " place=";
    core::append_canonical_text(out, actor.place);
    out += " has_position=";
    out += actor.has_position ? "1" : "0";
    out += " x=";
    out += std::to_string(actor.x);
    out += " y=";
    out += std::to_string(actor.y);
    out += " facing=";
    core::append_canonical_text(out, to_string(actor.facing));
    out += " interaction=";
    if (actor.interaction.has_value())
      append_reference(out, *actor.interaction);
    else
      out += "none";
    out += '\n';
  }
  for (const FieldObjectDefinition& object : world.objects)
  {
    out += "field_object world=";
    core::append_canonical_text(out, id.canonical());
    out += " name=";
    core::append_canonical_text(out, object.name);
    out += " label=";
    core::append_canonical_text(out, object.label);
    out += " place=";
    core::append_canonical_text(out, object.place);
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
      append_reference(out, *object.interaction);
    else
      out += "none";
    out += '\n';
  }
}

void append_requirement_records(std::string& out, const ContentId& holder, std::string_view record_kind,
                                std::vector<PresentationCapabilityRequirement> requirements)
{
  std::sort(requirements.begin(), requirements.end(),
            [](const PresentationCapabilityRequirement& first, const PresentationCapabilityRequirement& second)
            {
              if (first.capability != second.capability)
                return first.capability < second.capability;
              if (first.min_version != second.min_version)
                return first.min_version < second.min_version;
              if (first.fallback_capability != second.fallback_capability)
                return first.fallback_capability < second.fallback_capability;
              return first.fallback_version < second.fallback_version;
            });
  for (const PresentationCapabilityRequirement& requirement : requirements)
  {
    out += record_kind;
    out += " holder=";
    core::append_canonical_text(out, holder.canonical());
    out += " capability=";
    core::append_canonical_text(out, requirement.capability);
    out += " version=";
    out += std::to_string(requirement.min_version);
    out += " fallback=";
    if (requirement.fallback_capability.empty())
      out += "none";
    else
    {
      core::append_canonical_text(out, requirement.fallback_capability);
      out += '@';
      out += std::to_string(requirement.fallback_version);
    }
    out += '\n';
  }
}

void append_requirement_summary(std::string& out, const std::vector<PresentationCapabilityRequirement>& requirements)
{
  out += " requirements=";
  out += std::to_string(requirements.size());
}

void append_presentation_definition(std::string& out, const ContentId& id, const ContentDefinition& definition)
{
  if (const auto* visual = std::get_if<PresentationVisualDefinition>(&definition))
  {
    PresentationVisualDefinition value = *visual;
    normalize_presentation_definition(value);
    out += " payload=presentation_visual label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " kind=";
    core::append_canonical_text(out, to_string(value.kind));
    out += " width=";
    out += std::to_string(value.width);
    out += " height=";
    out += std::to_string(value.height);
    out += " color_mode=";
    core::append_canonical_text(out, to_string(value.color_mode));
    out += " palette=";
    out += std::to_string(value.palette.size());
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (std::size_t index = 0; index < value.palette.size(); ++index)
    {
      out += "presentation_palette visual=";
      core::append_canonical_text(out, id.canonical());
      out += " index=";
      out += std::to_string(index);
      out += " color=";
      core::append_canonical_text(out, value.palette[index]);
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* animation = std::get_if<PresentationAnimationDefinition>(&definition))
  {
    PresentationAnimationDefinition value = *animation;
    normalize_presentation_definition(value);
    out += " payload=presentation_animation label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " loop=";
    out += value.loop ? "1" : "0";
    out += " frames=";
    out += std::to_string(value.frames.size());
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (std::size_t index = 0; index < value.frames.size(); ++index)
    {
      out += "presentation_animation_frame animation=";
      core::append_canonical_text(out, id.canonical());
      out += " index=";
      out += std::to_string(index);
      out += " visual=";
      append_reference(out, value.frames[index].visual);
      out += " hold=";
      out += std::to_string(value.frames[index].hold_ticks);
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* scene = std::get_if<PresentationSceneDefinition>(&definition))
  {
    PresentationSceneDefinition value = *scene;
    normalize_presentation_definition(value);
    out += " payload=presentation_scene label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " backdrop=";
    core::append_canonical_text(out, value.backdrop_color);
    out += " camera=";
    out += std::to_string(value.camera.x);
    out += ',';
    out += std::to_string(value.camera.y);
    out += ',';
    out += std::to_string(value.camera.zoom);
    out += ',';
    out += std::to_string(value.camera.viewport_x);
    out += ',';
    out += std::to_string(value.camera.viewport_y);
    out += ',';
    out += std::to_string(value.camera.viewport_width);
    out += ',';
    out += std::to_string(value.camera.viewport_height);
    out += " transition=";
    core::append_canonical_text(out, to_string(value.transition.kind));
    out += '@';
    out += std::to_string(value.transition.ticks);
    out += " layers=";
    out += std::to_string(value.layers.size());
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (const PresentationLayerDefinition& layer : value.layers)
    {
      out += "presentation_layer scene=";
      core::append_canonical_text(out, id.canonical());
      out += " name=";
      core::append_canonical_text(out, layer.name);
      out += " visual=";
      if (layer.visual.has_value())
        append_reference(out, *layer.visual);
      else
        out += "none";
      out += " animation=";
      if (layer.animation.has_value())
        append_reference(out, *layer.animation);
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
      core::append_canonical_text(out, to_string(layer.blend));
      out += " effect=";
      core::append_canonical_text(out, to_string(layer.effect));
      out += " effect_params=";
      out += std::to_string(layer.effect_param1);
      out += ',';
      out += std::to_string(layer.effect_param2);
      out += " clip=";
      if (layer.has_clip)
      {
        out += std::to_string(layer.clip_x);
        out += ',';
        out += std::to_string(layer.clip_y);
        out += ',';
        out += std::to_string(layer.clip_width);
        out += ',';
        out += std::to_string(layer.clip_height);
      }
      else
      {
        out += "none";
      }
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* font = std::get_if<PresentationFontDefinition>(&definition))
  {
    PresentationFontDefinition value = *font;
    normalize_presentation_definition(value);
    out += " payload=presentation_font label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " family=";
    core::append_canonical_text(out, value.family);
    out += " style=";
    core::append_canonical_text(out, value.style);
    out += " proportional=";
    out += value.proportional ? "1" : "0";
    out += " ascent=";
    out += std::to_string(value.ascent);
    out += " descent=";
    out += std::to_string(value.descent);
    out += " ranges=";
    out += std::to_string(value.glyph_ranges.size());
    out += " fallback=";
    if (value.fallback.has_value())
      append_reference(out, *value.fallback);
    else
      out += "none";
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (const PresentationGlyphRange& range : value.glyph_ranges)
    {
      out += "presentation_glyph_range font=";
      core::append_canonical_text(out, id.canonical());
      out += " first=";
      out += std::to_string(range.first);
      out += " last=";
      out += std::to_string(range.last);
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* text = std::get_if<PresentationTextDefinition>(&definition))
  {
    PresentationTextDefinition value = *text;
    normalize_presentation_definition(value);
    out += " payload=presentation_text label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " key=";
    core::append_canonical_text(out, value.key);
    out += " execution_family=";
    core::append_canonical_text(out, to_string(value.execution_family));
    out += " default_locale=";
    core::append_canonical_text(out, value.default_locale);
    out += " default_text=";
    core::append_canonical_text(out, value.default_text);
    out += " entries=";
    out += std::to_string(value.entries.size());
    out += " font=";
    if (value.font.has_value())
      append_reference(out, *value.font);
    else
      out += "none";
    out += " fallback_locale=";
    if (value.fallback_locale.empty())
      out += "none";
    else
      core::append_canonical_text(out, value.fallback_locale);
    out += " alignment=";
    core::append_canonical_text(out, value.alignment);
    out += " max_width=";
    out += std::to_string(value.max_width);
    out += " max_lines=";
    out += std::to_string(value.max_lines);
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (const PresentationTextEntry& entry : value.entries)
    {
      out += "presentation_text_entry text=";
      core::append_canonical_text(out, id.canonical());
      out += " locale=";
      core::append_canonical_text(out, entry.locale);
      out += " value=";
      core::append_canonical_text(out, entry.text);
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* ui = std::get_if<PresentationUiDefinition>(&definition))
  {
    PresentationUiDefinition value = *ui;
    normalize_presentation_definition(value);
    out += " payload=presentation_ui label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " initial_focus=";
    if (value.initial_focus.empty())
      out += "none";
    else
      core::append_canonical_text(out, value.initial_focus);
    out += " elements=";
    out += std::to_string(value.elements.size());
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (const PresentationUiElementDefinition& element : value.elements)
    {
      out += "presentation_ui_element ui=";
      core::append_canonical_text(out, id.canonical());
      out += " name=";
      core::append_canonical_text(out, element.name);
      out += " kind=";
      core::append_canonical_text(out, element.kind);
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
        core::append_canonical_text(out, element.action);
      out += " text=";
      if (element.text.has_value())
        append_reference(out, *element.text);
      else
        out += "none";
      out += " visual=";
      if (element.visual.has_value())
        append_reference(out, *element.visual);
      else
        out += "none";
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* audio = std::get_if<PresentationAudioDefinition>(&definition))
  {
    PresentationAudioDefinition value = *audio;
    normalize_presentation_definition(value);
    out += " payload=presentation_audio label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " kind=";
    core::append_canonical_text(out, to_string(value.kind));
    out += " representation=";
    core::append_canonical_text(out, to_string(value.representation));
    out += " tempo=";
    out += std::to_string(value.tempo);
    out += " loop=";
    out += value.loop ? "1" : "0";
    out += " loop_start=";
    out += std::to_string(value.loop_start);
    out += " loop_end=";
    out += std::to_string(value.loop_end);
    out += " steps=";
    out += std::to_string(value.steps.size());
    out += " sample_frames=";
    out += std::to_string(value.sample_frames);
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (std::size_t index = 0; index < value.steps.size(); ++index)
    {
      const PresentationAudioStep& step = value.steps[index];
      out += "presentation_audio_step audio=";
      core::append_canonical_text(out, id.canonical());
      out += " index=";
      out += std::to_string(index);
      out += " tick=";
      out += std::to_string(step.tick);
      out += " tone=";
      out += std::to_string(step.tone);
      out += " duration=";
      out += std::to_string(step.duration_ticks);
      out += " gain=";
      out += std::to_string(step.gain);
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  if (const auto* cue = std::get_if<PresentationCueDefinition>(&definition))
  {
    PresentationCueDefinition value = *cue;
    normalize_presentation_definition(value);
    out += " payload=presentation_cue label=";
    core::append_canonical_text(out, value.label);
    out += " description=";
    core::append_canonical_text(out, value.description);
    out += " entries=";
    out += std::to_string(value.entries.size());
    append_requirement_summary(out, value.requirements);
    out += '\n';
    for (const PresentationCueEntry& entry : value.entries)
    {
      out += "presentation_cue_entry cue=";
      core::append_canonical_text(out, id.canonical());
      out += " tick=";
      out += std::to_string(entry.tick);
      out += " action=";
      core::append_canonical_text(out, to_string(entry.action));
      out += " audio=";
      if (entry.audio.has_value())
        append_reference(out, *entry.audio);
      else
        out += "none";
      out += " gain=";
      out += std::to_string(entry.gain);
      out += " duration=";
      out += std::to_string(entry.duration_ticks);
      out += " loop=";
      out += entry.loop ? "1" : "0";
      out += '\n';
    }
    append_requirement_records(out, id, "presentation_requirement", value.requirements);
    return;
  }
  const auto& show = std::get<PresentationShowDefinition>(definition);
  PresentationShowDefinition value = show;
  normalize_presentation_definition(value);
  out += " payload=presentation_show label=";
  core::append_canonical_text(out, value.label);
  out += " description=";
  core::append_canonical_text(out, value.description);
  out += " scene=";
  append_reference(out, value.scene);
  out += " ui=";
  append_reference(out, value.ui);
  out += " cue=";
  append_reference(out, value.cue);
  out += " texts=";
  out += std::to_string(value.texts.size());
  out += " font=";
  if (value.font.has_value())
    append_reference(out, *value.font);
  else
    out += "none";
  out += " default_locale=";
  core::append_canonical_text(out, value.default_locale);
  out += " fallback_locale=";
  core::append_canonical_text(out, value.fallback_locale);
  append_requirement_summary(out, value.requirements);
  out += '\n';
  for (const ContentReference& text : value.texts)
  {
    out += "presentation_show_text show=";
    core::append_canonical_text(out, id.canonical());
    out += " text=";
    append_reference(out, text);
    out += '\n';
  }
  append_requirement_records(out, id, "presentation_requirement", value.requirements);
}

void append_battle_delta_list(std::string& out, const std::vector<BattleDelta>& deltas)
{
  out += std::to_string(deltas.size());
  for (const BattleDelta& delta : deltas)
  {
    out += ':';
    out += delta.attribute.canonical();
    out += '=';
    out += std::to_string(delta.amount);
  }
}

void append_battle_definition(std::string& out, const ContentId& id, const BattleProfileDefinition& value)
{
  out += " payload=battle_profile id=";
  core::append_canonical_text(out, id.canonical());
  out += " label=";
  core::append_canonical_text(out, value.label);
  out += " description=";
  core::append_canonical_text(out, value.description);
  out += " version=" + std::to_string(value.provider_version);
  out += " script=";
  append_reference(out, value.script);
  out += " provider=" + value.provider_tag;
  out += " player_team=" + value.player_team;
  out += " scheduling=" + std::string(to_string(value.scheduling));
  out += " threshold=" + std::to_string(value.ready_threshold);
  out += " reset=" + std::to_string(value.ready_reset);
  out += " initial=" + std::to_string(value.initial_readiness);
  out += " party_max=" + std::to_string(value.party_max_active);
  out += " progression=" + std::to_string(value.progression_xp_per_level);
  out += " progression_attr=" + value.progression_attribute.canonical();
  out += " hooks=" + std::to_string(value.hooks.size());
  for (const BattleHookBinding& hook : value.hooks)
    out += ":" + hook.hook + "=" + hook.function;
  out += " outcomes=" + std::to_string(value.outcomes.size());
  for (const BattleOutcomeDefinition& outcome : value.outcomes)
    out += ":" + outcome.token + "=" + (outcome.success ? "1" : "0");
  out += " attributes=" + std::to_string(value.attributes.size());
  for (const BattleAttributeDefinition& attribute : value.attributes)
  {
    out += ':' + attribute.id.canonical() + '=';
    core::append_canonical_text(out, attribute.label);
    out += ":" + std::to_string(attribute.minimum) + "/" + std::to_string(attribute.maximum) + "/" +
           std::to_string(attribute.initial) + (attribute.defeat_at_minimum ? "/d" : "");
  }
  out += " statuses=" + std::to_string(value.statuses.size());
  for (const BattleStatusDefinition& status : value.statuses)
  {
    out += ':' + status.id.canonical() + "=" + std::to_string(status.duration) + "/" +
           std::string(to_string(status.stacking)) + (status.prevents_action ? "/p" : "");
    append_battle_delta_list(out, status.modifiers);
    append_battle_delta_list(out, status.periodic);
  }
  out += " actions=" + std::to_string(value.actions.size());
  for (const BattleActionDefinition& action : value.actions)
  {
    out += ':' + action.id.canonical() + "=";
    core::append_canonical_text(out, action.label);
    out += ":" + std::string(to_string(action.target_mode));
    append_battle_delta_list(out, action.costs);
    append_battle_delta_list(out, action.base_deltas);
    out += action.applies_status.has_value() ? "/" + action.applies_status->canonical() : "/none";
    out += ":" + std::to_string(action.status_turns) + ":" + std::to_string(action.move_dx) + "," +
           std::to_string(action.move_dy) + ":" + std::to_string(action.roll_bound);
  }
  out += " equipment=" + std::to_string(value.equipment.size());
  for (const BattleEquipmentDefinition& equipment : value.equipment)
  {
    out += ':' + equipment.id.canonical() + '=';
    core::append_canonical_text(out, equipment.label);
    out += ':' + equipment.slot;
    append_battle_delta_list(out, equipment.bonuses);
  }
  out += " characters=" + std::to_string(value.characters.size());
  for (const BattleCharacterDefinition& character : value.characters)
  {
    out += ':' + character.id.canonical() + '=';
    core::append_canonical_text(out, character.label);
    append_battle_delta_list(out, character.attributes);
    for (const ContentId& action : character.actions)
      out += "/a=" + action.canonical();
    for (const ContentId& equipment : character.equipment)
      out += "/e=" + equipment.canonical();
    for (const std::string& slot : character.equipment_slots)
      out += "/s=" + slot;
    for (const std::string& tag : character.tags)
      out += "/t=" + tag;
  }
  out += " encounters=" + std::to_string(value.encounters.size());
  for (const BattleEncounterDefinition& encounter : value.encounters)
  {
    out += ':' + encounter.id.canonical() + '=';
    core::append_canonical_text(out, encounter.label);
    for (const BattleEncounterParticipant& participant : encounter.participants)
    {
      out += "/p=" + participant.slot + ":" + participant.character.canonical() + ':' + participant.team + ':' +
             std::string(to_string(participant.controller)) + ":" + std::to_string(participant.x) + "," +
             std::to_string(participant.y);
      for (const ContentId& equipment : participant.equipment)
        out += "/e=" + equipment.canonical();
    }
    for (const BattleRewardDefinition& reward : encounter.rewards)
    {
      out += "/r=" + reward.token;
      append_reference(out, reward.counter);
      out += ":" + std::to_string(reward.base) + (reward.progression ? ":progress" : "");
    }
    for (const BattleConsequenceDefinition& consequence : encounter.consequences)
    {
      out += "/c=" + consequence.token;
      append_reference(out, consequence.flag);
      out += consequence.value ? ":1" : ":0";
    }
  }
  out += '\n';
}

void append_definition_line(std::string& out, const ContentDefinition& definition)
{
  if (const auto* trait = std::get_if<SyntheticTraitDefinition>(&definition))
  {
    append_synthetic_definition_line(out, SyntheticDefinition{*trait});
    return;
  }
  if (const auto* option = std::get_if<SyntheticOptionDefinition>(&definition))
  {
    append_synthetic_definition_line(out, SyntheticDefinition{*option});
    return;
  }
  const ContentId& id = definition_id(definition);
  out += "definition id=";
  out += id.canonical();
  out += " family=";
  out += definition_family_name(definition);
  if (const auto* campaign = std::get_if<CampaignDefinition>(&definition))
  {
    out += " payload=definition label=";
    core::append_canonical_text(out, campaign->label);
    out += " description=";
    core::append_canonical_text(out, campaign->description);
    out += " profile=";
    core::append_canonical_text(out, campaign->profile_name);
    std::vector<PackageId> roots = campaign->root_packages;
    std::sort(roots.begin(), roots.end());
    out += " roots=";
    for (std::size_t index = 0; index < roots.size(); ++index)
    {
      if (index != 0u)
        out += ',';
      core::append_canonical_text(out, roots[index].value());
    }
    out += " bootstrap=";
    append_reference(out, campaign->bootstrap);
    out += '\n';
    return;
  }
  if (const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&definition))
  {
    out += " payload=bootstrap label=";
    core::append_canonical_text(out, bootstrap->label);
    out += " stage=";
    append_reference(out, bootstrap->initial_stage);
    std::vector<CampaignCounterInitial> counters = bootstrap->initial_counters;
    std::sort(counters.begin(), counters.end(),
              [](const CampaignCounterInitial& first, const CampaignCounterInitial& second)
              { return first.counter.target < second.counter.target; });
    std::vector<CampaignFlagInitial> flags = bootstrap->initial_flags;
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
      core::append_canonical_text(out, id.canonical());
      out += " target=";
      append_reference(out, entry.counter);
      out += " value=";
      out += std::to_string(entry.value);
      out += '\n';
    }
    for (const CampaignFlagInitial& entry : flags)
    {
      out += "bootstrap_flag bootstrap=";
      core::append_canonical_text(out, id.canonical());
      out += " target=";
      append_reference(out, entry.flag);
      out += " value=";
      out += entry.value ? "1" : "0";
      out += '\n';
    }
    if (bootstrap->field_world.has_value())
    {
      out += "bootstrap_field bootstrap=";
      core::append_canonical_text(out, id.canonical());
      out += " target=";
      append_reference(out, *bootstrap->field_world);
      out += '\n';
    }
    if (bootstrap->presentation.has_value())
    {
      out += "bootstrap_presentation bootstrap=";
      core::append_canonical_text(out, id.canonical());
      out += " target=";
      append_reference(out, *bootstrap->presentation);
      out += '\n';
    }
    return;
  }
  if (const auto* counter = std::get_if<CampaignCounterDefinition>(&definition))
  {
    out += " payload=counter label=";
    core::append_canonical_text(out, counter->label);
    out += " minimum=";
    out += std::to_string(counter->minimum);
    out += " maximum=";
    out += std::to_string(counter->maximum);
    out += " initial=";
    out += std::to_string(counter->initial_value);
    out += '\n';
    return;
  }
  if (const auto* flag = std::get_if<CampaignFlagDefinition>(&definition))
  {
    out += " payload=flag label=";
    core::append_canonical_text(out, flag->label);
    out += '\n';
    return;
  }
  if (const auto* stage = std::get_if<CampaignStageDefinition>(&definition))
  {
    out += " payload=stage label=";
    core::append_canonical_text(out, stage->label);
    out += " description=";
    core::append_canonical_text(out, stage->description);
    out += " transitions=";
    out += std::to_string(stage->transitions.size());
    out += '\n';
    append_campaign_stage_records(out, id, *stage);
    return;
  }
  if (const auto* outcome = std::get_if<CampaignOutcomeDefinition>(&definition))
  {
    out += " payload=outcome label=";
    core::append_canonical_text(out, outcome->label);
    out += " description=";
    core::append_canonical_text(out, outcome->description);
    out += " success=";
    out += outcome->success ? "1" : "0";
    out += '\n';
    return;
  }
  if (const auto* script = std::get_if<ScriptDefinition>(&definition))
  {
    out += " payload=script label=";
    core::append_canonical_text(out, script->label);
    out += " description=";
    core::append_canonical_text(out, script->description);
    out += " source=";
    core::append_canonical_text(out, script->source);
    out += " entry=";
    core::append_canonical_text(out, script->entry);
    out += " host_api=";
    out += std::to_string(script->host_api_version);
    std::vector<std::string> capabilities = script->requested_capabilities;
    std::sort(capabilities.begin(), capabilities.end());
    out += " capabilities=";
    for (std::size_t index = 0; index < capabilities.size(); ++index)
    {
      if (index != 0u)
        out += ',';
      core::append_canonical_text(out, capabilities[index]);
    }
    out += '\n';
    return;
  }
  if (const auto* field_world = std::get_if<FieldWorldDefinition>(&definition))
  {
    append_field_world_definition(out, id, *field_world);
    return;
  }
  if (const auto* battle = std::get_if<BattleProfileDefinition>(&definition))
  {
    append_battle_definition(out, id, *battle);
    return;
  }
  if (!std::holds_alternative<EventDefinition>(definition))
  {
    append_presentation_definition(out, id, definition);
    return;
  }
  const auto& event = std::get<EventDefinition>(definition);
  out += " payload=event label=";
  core::append_canonical_text(out, event.label);
  out += " description=";
  core::append_canonical_text(out, event.description);
  out += " trigger=";
  core::append_canonical_text(out, event.trigger);
  out += " context=";
  core::append_canonical_text(out, to_string(event.context));
  out += " script=";
  append_reference(out, event.script);
  out += '\n';
}

std::string_view action_family_name(const CompositionAction& action) noexcept
{
  if (std::holds_alternative<SyntheticTraitReplacement>(action) ||
      std::holds_alternative<SyntheticTraitOverlay>(action))
    return kSyntheticTraitFamily;
  if (std::holds_alternative<SyntheticOptionReplacement>(action) ||
      std::holds_alternative<SyntheticOptionOverlay>(action))
    return kSyntheticOptionFamily;
  if (std::holds_alternative<CampaignDefinitionReplacement>(action))
    return kCampaignDefinitionFamily;
  if (std::holds_alternative<CampaignBootstrapReplacement>(action))
    return kCampaignBootstrapFamily;
  if (std::holds_alternative<CampaignCounterReplacement>(action))
    return kCampaignCounterFamily;
  if (std::holds_alternative<CampaignFlagReplacement>(action))
    return kCampaignFlagFamily;
  if (std::holds_alternative<CampaignStageReplacement>(action) || std::holds_alternative<CampaignStageOverlay>(action))
    return kCampaignStageFamily;
  if (std::holds_alternative<CampaignOutcomeReplacement>(action) ||
      std::holds_alternative<CampaignOutcomeOverlay>(action))
    return kCampaignOutcomeFamily;
  if (std::holds_alternative<ScriptDefinitionReplacement>(action))
    return kScriptDefinitionFamily;
  if (std::holds_alternative<EventDefinitionReplacement>(action))
    return kEventDefinitionFamily;
  if (std::holds_alternative<FieldWorldReplacement>(action))
    return kFieldWorldFamily;
  if (std::holds_alternative<PresentationVisualReplacement>(action))
    return kPresentationVisualFamily;
  if (std::holds_alternative<PresentationAnimationReplacement>(action))
    return kPresentationAnimationFamily;
  if (std::holds_alternative<PresentationSceneReplacement>(action))
    return kPresentationSceneFamily;
  if (std::holds_alternative<PresentationFontReplacement>(action))
    return kPresentationFontFamily;
  if (std::holds_alternative<PresentationTextReplacement>(action))
    return kPresentationTextFamily;
  if (std::holds_alternative<PresentationUiReplacement>(action))
    return kPresentationUiFamily;
  if (std::holds_alternative<PresentationAudioReplacement>(action))
    return kPresentationAudioFamily;
  if (std::holds_alternative<PresentationCueReplacement>(action))
    return kPresentationCueFamily;
  if (std::holds_alternative<PresentationShowReplacement>(action))
    return kPresentationShowFamily;
  if (std::holds_alternative<BattleProfileReplacement>(action))
    return kBattleProfileFamily;
  return {};
}

void collect_transition_references(const std::vector<CampaignTransition>& transitions, std::vector<ReferenceSite>& out)
{
  for (const CampaignTransition& transition : transitions)
  {
    for (const CampaignCondition& condition : transition.conditions)
    {
      const std::string_view required =
        condition.kind == CampaignConditionKind::flag_equals ? kCampaignFlagFamily : kCampaignCounterFamily;
      out.push_back(ReferenceSite{&condition.target, required, false});
    }
    for (const CampaignEffect& effect : transition.effects)
    {
      const std::string_view required =
        effect.kind == CampaignEffectKind::flag_set ? kCampaignFlagFamily : kCampaignCounterFamily;
      out.push_back(ReferenceSite{&effect.target, required, false});
    }
    out.push_back(ReferenceSite{&transition.target, {}, true});
  }
}

void collect_definition_references(const ContentDefinition& definition, std::vector<ReferenceSite>& out)
{
  if (const auto* option = std::get_if<SyntheticOptionDefinition>(&definition))
  {
    if (option->trait.has_value())
      out.push_back(ReferenceSite{&(*option->trait), kSyntheticTraitFamily, false});
  }
  else if (const auto* campaign = std::get_if<CampaignDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&campaign->bootstrap, kCampaignBootstrapFamily, false});
  }
  else if (const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&bootstrap->initial_stage, kCampaignStageFamily, false});
    if (bootstrap->field_world.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->field_world), kFieldWorldFamily, false});
    if (bootstrap->presentation.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->presentation), kPresentationShowFamily, false});
    for (const CampaignCounterInitial& entry : bootstrap->initial_counters)
      out.push_back(ReferenceSite{&entry.counter, kCampaignCounterFamily, false});
    for (const CampaignFlagInitial& entry : bootstrap->initial_flags)
      out.push_back(ReferenceSite{&entry.flag, kCampaignFlagFamily, false});
  }
  else if (const auto* stage = std::get_if<CampaignStageDefinition>(&definition))
  {
    collect_transition_references(stage->transitions, out);
  }
  else if (const auto* event = std::get_if<EventDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&event->script, kScriptDefinitionFamily, false});
  }
  else if (const auto* field_world = std::get_if<FieldWorldDefinition>(&definition))
  {
    for (const FieldActorDefinition& actor : field_world->actors)
      if (actor.interaction.has_value())
        out.push_back(ReferenceSite{&(*actor.interaction), kEventDefinitionFamily, false});
    for (const FieldObjectDefinition& object : field_world->objects)
      if (object.interaction.has_value())
        out.push_back(ReferenceSite{&(*object.interaction), kEventDefinitionFamily, false});
  }
  else if (const auto* animation = std::get_if<PresentationAnimationDefinition>(&definition))
  {
    for (const PresentationAnimationFrame& frame : animation->frames)
      out.push_back(ReferenceSite{&frame.visual, kPresentationVisualFamily, false});
  }
  else if (const auto* scene = std::get_if<PresentationSceneDefinition>(&definition))
  {
    for (const PresentationLayerDefinition& layer : scene->layers)
    {
      if (layer.visual.has_value())
        out.push_back(ReferenceSite{&(*layer.visual), kPresentationVisualFamily, false});
      if (layer.animation.has_value())
        out.push_back(ReferenceSite{&(*layer.animation), kPresentationAnimationFamily, false});
    }
  }
  else if (const auto* font = std::get_if<PresentationFontDefinition>(&definition))
  {
    if (font->fallback.has_value())
      out.push_back(ReferenceSite{&(*font->fallback), kPresentationFontFamily, false});
  }
  else if (const auto* text = std::get_if<PresentationTextDefinition>(&definition))
  {
    if (text->font.has_value())
      out.push_back(ReferenceSite{&(*text->font), kPresentationFontFamily, false});
  }
  else if (const auto* ui = std::get_if<PresentationUiDefinition>(&definition))
  {
    for (const PresentationUiElementDefinition& element : ui->elements)
    {
      if (element.text.has_value())
        out.push_back(ReferenceSite{&(*element.text), kPresentationTextFamily, false});
      if (element.visual.has_value())
        out.push_back(ReferenceSite{&(*element.visual), kPresentationVisualFamily, false});
    }
  }
  else if (const auto* cue = std::get_if<PresentationCueDefinition>(&definition))
  {
    for (const PresentationCueEntry& entry : cue->entries)
      if (entry.audio.has_value())
        out.push_back(ReferenceSite{&(*entry.audio), kPresentationAudioFamily, false});
  }
  else if (const auto* battle = std::get_if<BattleProfileDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&battle->script, kScriptDefinitionFamily, false});
    for (const BattleEncounterDefinition& encounter : battle->encounters)
    {
      for (const BattleRewardDefinition& reward : encounter.rewards)
        out.push_back(ReferenceSite{&reward.counter, kCampaignCounterFamily, false});
      for (const BattleConsequenceDefinition& consequence : encounter.consequences)
        out.push_back(ReferenceSite{&consequence.flag, kCampaignFlagFamily, false});
    }
  }
  else if (const auto* show = std::get_if<PresentationShowDefinition>(&definition))
  {
    out.push_back(ReferenceSite{&show->scene, kPresentationSceneFamily, false});
    out.push_back(ReferenceSite{&show->ui, kPresentationUiFamily, false});
    out.push_back(ReferenceSite{&show->cue, kPresentationCueFamily, false});
    for (const ContentReference& text_ref : show->texts)
      out.push_back(ReferenceSite{&text_ref, kPresentationTextFamily, false});
    if (show->font.has_value())
      out.push_back(ReferenceSite{&(*show->font), kPresentationFontFamily, false});
  }
}

void collect_operation_references(const ContentOperation& operation, std::vector<ReferenceSite>& out)
{
  if (const auto* replacement = std::get_if<SyntheticOptionReplacement>(&operation.action))
  {
    if (replacement->trait.has_value())
      out.push_back(ReferenceSite{&(*replacement->trait), kSyntheticTraitFamily, false});
  }
  else if (const auto* option_overlay = std::get_if<SyntheticOptionOverlay>(&operation.action))
  {
    if (option_overlay->set_trait.has_value())
      out.push_back(ReferenceSite{&(*option_overlay->set_trait), kSyntheticTraitFamily, false});
  }
  else if (const auto* campaign = std::get_if<CampaignDefinitionReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&campaign->bootstrap, kCampaignBootstrapFamily, false});
  }
  else if (const auto* bootstrap = std::get_if<CampaignBootstrapReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&bootstrap->initial_stage, kCampaignStageFamily, false});
    if (bootstrap->field_world.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->field_world), kFieldWorldFamily, false});
    if (bootstrap->presentation.has_value())
      out.push_back(ReferenceSite{&(*bootstrap->presentation), kPresentationShowFamily, false});
    for (const CampaignCounterInitial& entry : bootstrap->initial_counters)
      out.push_back(ReferenceSite{&entry.counter, kCampaignCounterFamily, false});
    for (const CampaignFlagInitial& entry : bootstrap->initial_flags)
      out.push_back(ReferenceSite{&entry.flag, kCampaignFlagFamily, false});
  }
  else if (const auto* stage = std::get_if<CampaignStageReplacement>(&operation.action))
  {
    collect_transition_references(stage->transitions, out);
  }
  else if (const auto* stage_overlay = std::get_if<CampaignStageOverlay>(&operation.action))
  {
    if (stage_overlay->transitions.has_value())
      collect_transition_references(*stage_overlay->transitions, out);
  }
  else if (const auto* event = std::get_if<EventDefinitionReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&event->script, kScriptDefinitionFamily, false});
  }
  else if (const auto* field_world = std::get_if<FieldWorldReplacement>(&operation.action))
  {
    for (const FieldActorDefinition& actor : field_world->world.actors)
      if (actor.interaction.has_value())
        out.push_back(ReferenceSite{&(*actor.interaction), kEventDefinitionFamily, false});
    for (const FieldObjectDefinition& object : field_world->world.objects)
      if (object.interaction.has_value())
        out.push_back(ReferenceSite{&(*object.interaction), kEventDefinitionFamily, false});
  }
  else if (const auto* animation_replacement = std::get_if<PresentationAnimationReplacement>(&operation.action))
  {
    for (const PresentationAnimationFrame& frame : animation_replacement->animation.frames)
      out.push_back(ReferenceSite{&frame.visual, kPresentationVisualFamily, false});
  }
  else if (const auto* scene_replacement = std::get_if<PresentationSceneReplacement>(&operation.action))
  {
    for (const PresentationLayerDefinition& layer : scene_replacement->scene.layers)
    {
      if (layer.visual.has_value())
        out.push_back(ReferenceSite{&(*layer.visual), kPresentationVisualFamily, false});
      if (layer.animation.has_value())
        out.push_back(ReferenceSite{&(*layer.animation), kPresentationAnimationFamily, false});
    }
  }
  else if (const auto* font_replacement = std::get_if<PresentationFontReplacement>(&operation.action))
  {
    if (font_replacement->font.fallback.has_value())
      out.push_back(ReferenceSite{&(*font_replacement->font.fallback), kPresentationFontFamily, false});
  }
  else if (const auto* text_replacement = std::get_if<PresentationTextReplacement>(&operation.action))
  {
    if (text_replacement->text.font.has_value())
      out.push_back(ReferenceSite{&(*text_replacement->text.font), kPresentationFontFamily, false});
  }
  else if (const auto* ui_replacement = std::get_if<PresentationUiReplacement>(&operation.action))
  {
    for (const PresentationUiElementDefinition& element : ui_replacement->ui.elements)
    {
      if (element.text.has_value())
        out.push_back(ReferenceSite{&(*element.text), kPresentationTextFamily, false});
      if (element.visual.has_value())
        out.push_back(ReferenceSite{&(*element.visual), kPresentationVisualFamily, false});
    }
  }
  else if (const auto* cue_replacement = std::get_if<PresentationCueReplacement>(&operation.action))
  {
    for (const PresentationCueEntry& entry : cue_replacement->cue.entries)
      if (entry.audio.has_value())
        out.push_back(ReferenceSite{&(*entry.audio), kPresentationAudioFamily, false});
  }
  else if (const auto* battle_replacement = std::get_if<BattleProfileReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&battle_replacement->profile.script, kScriptDefinitionFamily, false});
    for (const BattleEncounterDefinition& encounter : battle_replacement->profile.encounters)
    {
      for (const BattleRewardDefinition& reward : encounter.rewards)
        out.push_back(ReferenceSite{&reward.counter, kCampaignCounterFamily, false});
      for (const BattleConsequenceDefinition& consequence : encounter.consequences)
        out.push_back(ReferenceSite{&consequence.flag, kCampaignFlagFamily, false});
    }
  }
  else if (const auto* show_replacement = std::get_if<PresentationShowReplacement>(&operation.action))
  {
    out.push_back(ReferenceSite{&show_replacement->show.scene, kPresentationSceneFamily, false});
    out.push_back(ReferenceSite{&show_replacement->show.ui, kPresentationUiFamily, false});
    out.push_back(ReferenceSite{&show_replacement->show.cue, kPresentationCueFamily, false});
    for (const ContentReference& text : show_replacement->show.texts)
      out.push_back(ReferenceSite{&text, kPresentationTextFamily, false});
    if (show_replacement->show.font.has_value())
      out.push_back(ReferenceSite{&(*show_replacement->show.font), kPresentationFontFamily, false});
  }
}

CompositionHistoryOperation history_operation(CompositionOperationKind kind) noexcept
{
  switch (kind)
  {
    case CompositionOperationKind::replace:
      return CompositionHistoryOperation::replace;
    case CompositionOperationKind::overlay:
      return CompositionHistoryOperation::overlay;
    case CompositionOperationKind::disable:
      return CompositionHistoryOperation::disable;
    case CompositionOperationKind::remove:
      return CompositionHistoryOperation::remove;
  }
  return CompositionHistoryOperation::replace;
}

bool package_ordered(const ClosureMap& closures, const PackageId& first, const PackageId& second)
{
  const auto first_iterator = closures.find(first);
  if (first_iterator != closures.end() && first_iterator->second.contains(second))
    return true;
  const auto second_iterator = closures.find(second);
  return second_iterator != closures.end() && second_iterator->second.contains(first);
}

core::Status validate_reference_semantics(const ReferenceSite& site, const ContentId& holder,
                                          const ContentPackage& author, bool from_operation, const BaseMap& base_map,
                                          const ClosureMap& closures, const ContentLimits& limits)
{
  const auto subject = [&]() -> std::string
  {
    if (from_operation)
    {
      return "Reference in operation by package '" + author.id.value() + "' (contributor '" +
             author.contributor.value() + "') on '" + holder.canonical() + "'";
    }
    return "Reference from '" + holder.canonical() + "' (package '" + author.id.value() + "', contributor '" +
           author.contributor.value() + "')";
  };

  const ContentReference& reference = *site.reference;
  if (!reference.expected_family.valid() || reference.expected_family.value().size() > limits.max_family_length ||
      !reference.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Content reference has an invalid expected family or target identity");
  }
  if (reference.expected_family != reference.target.family())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.reference_family_mismatch",
                               subject() + " to '" + reference.target.canonical() + "' expects family '" +
                                 reference.expected_family.value() + "' but the target identity family is '" +
                                 reference.target.family().value() + "'");
  }
  if (!site.required_family.empty() && reference.expected_family.value() != site.required_family)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.reference_family_mismatch",
                               subject() + " to '" + reference.target.canonical() + "' declares family '" +
                                 reference.expected_family.value() + "' but references of this field require family '" +
                                 std::string(site.required_family) + "'");
  }
  if (site.stage_or_outcome)
  {
    const std::string_view family = reference.expected_family.value();
    if (family != kCampaignStageFamily && family != kCampaignOutcomeFamily)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.reference_family_mismatch",
                                 subject() + " to '" + reference.target.canonical() +
                                   "' requires target family 'campaign.stage' or 'campaign.outcome'");
    }
  }
  const auto target_iterator = base_map.find(reference.target);
  if (target_iterator == base_map.end())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.reference_unresolved",
                               subject() + " to '" + reference.target.canonical() +
                                 "' cannot be resolved: target is not defined by any selected package");
  }
  const PackageId& owner_id = target_iterator->second.owner->id;
  const auto closure_iterator = closures.find(author.id);
  const bool visible =
    owner_id == author.id || (closure_iterator != closures.end() && closure_iterator->second.contains(owner_id));
  if (!visible)
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.reference_not_visible",
      subject() + " to '" + reference.target.canonical() + "' is not visible: target is owned by package '" +
        owner_id.value() + "' which is not package '" + author.id.value() + "' or one of its declared dependencies");
  }
  return core::Status::ok();
}

} // namespace

core::Status resolve_content(const PackageCatalog& catalog, const ContentProfile& profile,
                             std::shared_ptr<const ResolvedContent>& out, const ResolutionOptions& options)
{
  const ContentLimits& limits = options.limits;
  if (!detail::valid_profile_name(profile.name, limits))
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.invalid_profile",
      "Invalid resolution profile name '" + detail::diagnostic_excerpt(profile.name) +
        "': expected a lowercase ASCII letter followed by lowercase letters, digits, '_', '-' or '.', within " +
        std::to_string(limits.max_profile_name_length) + " bytes");
  }

  std::vector<PackageId> roots = profile.packages;
  for (const PackageId& root : roots)
  {
    if (!root.valid())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_profile",
                                 "Profile '" + profile.name + "' contains an invalid package identifier");
    }
  }
  std::sort(roots.begin(), roots.end());
  for (std::size_t index = 1; index < roots.size(); ++index)
  {
    if (roots[index - 1] == roots[index])
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_profile",
                                 "Profile '" + profile.name + "' lists package '" + roots[index].value() +
                                   "' more than once");
    }
  }

  enum class VisitState : std::uint8_t
  {
    visiting,
    done,
  };

  std::map<PackageId, VisitState> visit_state;
  std::vector<PackageId> stack;
  std::vector<const ContentPackage*> order;
  std::size_t visited_count = 0;

  std::function<core::Status(const PackageId&)> visit = [&](const PackageId& package_id) -> core::Status
  {
    const auto state_iterator = visit_state.find(package_id);
    if (state_iterator != visit_state.end())
    {
      if (state_iterator->second == VisitState::done)
        return core::Status::ok();
      return core::Status::error(core::ErrorCategory::validation, "content.dependency_cycle",
                                 "Dependency cycle detected at package '" + package_id.value() + "'");
    }

    const ContentPackage* package = catalog.find(package_id);
    if (package == nullptr)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.missing_dependency",
                                 "Package '" + package_id.value() + "' is not present in the catalog");
    }
    if (visited_count >= limits.max_packages)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                 "Resolution exceeds selected package limit of " + std::to_string(limits.max_packages));
    }
    ++visited_count;
    const core::Status package_validation = validate_package(*package, limits);
    if (!package_validation)
      return package_validation;

    visit_state.emplace(package_id, VisitState::visiting);
    stack.push_back(package_id);

    std::vector<PackageDependency> dependencies = package->dependencies;
    std::sort(dependencies.begin(), dependencies.end(),
              [](const PackageDependency& first, const PackageDependency& second) { return first.id < second.id; });
    for (const PackageDependency& dependency : dependencies)
    {
      const ContentPackage* target = catalog.find(dependency.id);
      if (target == nullptr)
      {
        if (dependency.optional)
          continue;
        return core::Status::error(core::ErrorCategory::validation, "content.missing_dependency",
                                   "Package '" + package->id.value() + "' (contributor '" +
                                     package->contributor.value() + "') requires dependency '" + dependency.id.value() +
                                     "' satisfying '" + dependency.constraint.canonical() +
                                     "' but the catalog has no such package");
      }
      if (!dependency.constraint.matches(target->version))
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.dependency_version_mismatch",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() + "') requires " +
            (dependency.optional ? "optional " : "") + "dependency '" + dependency.id.value() + "' satisfying '" +
            dependency.constraint.canonical() + "' but the available version is '" + target->version.canonical() + "'");
      }
      const auto target_state = visit_state.find(dependency.id);
      if (target_state != visit_state.end() && target_state->second == VisitState::visiting)
      {
        std::string cycle;
        const auto position = std::find(stack.begin(), stack.end(), dependency.id);
        for (auto iterator = position; iterator != stack.end(); ++iterator)
        {
          cycle += iterator->value();
          cycle += " -> ";
        }
        cycle += dependency.id.value();
        return core::Status::error(core::ErrorCategory::validation, "content.dependency_cycle",
                                   "Dependency cycle detected: " + cycle);
      }
      const core::Status dependency_status = visit(dependency.id);
      if (!dependency_status)
        return dependency_status;
    }

    stack.pop_back();
    visit_state[package_id] = VisitState::done;
    order.push_back(package);
    return core::Status::ok();
  };

  for (const PackageId& root : roots)
  {
    if (catalog.find(root) == nullptr)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.missing_dependency",
                                 "Selected package '" + root.value() + "' is not present in the catalog");
    }
    const core::Status root_status = visit(root);
    if (!root_status)
      return root_status;
  }

  std::vector<const ContentPackage*> sorted_packages = order;
  std::sort(sorted_packages.begin(), sorted_packages.end(),
            [](const ContentPackage* first, const ContentPackage* second) { return first->id < second->id; });

  std::map<ContentNamespace, const ContentPackage*> namespace_owners;
  for (const ContentPackage* package : sorted_packages)
  {
    std::vector<ContentNamespace> namespaces = package->owned_namespaces;
    std::sort(namespaces.begin(), namespaces.end());
    for (const ContentNamespace& name_space : namespaces)
    {
      const auto [iterator, inserted] = namespace_owners.emplace(name_space, package);
      if (!inserted)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.namespace_conflict",
                                   "Namespace '" + name_space.value() + "' is owned by both package '" +
                                     iterator->second->id.value() + "' (contributor '" +
                                     iterator->second->contributor.value() + "') and package '" + package->id.value() +
                                     "' (contributor '" + package->contributor.value() + "')");
      }
    }
  }

  std::vector<BaseEntry> base_entries;
  for (const ContentPackage* package : sorted_packages)
    for (const ContentDefinition& definition : package->definitions)
      base_entries.push_back(BaseEntry{&definition, package});
  std::sort(base_entries.begin(), base_entries.end(),
            [](const BaseEntry& first, const BaseEntry& second)
            {
              const ContentId& first_id = definition_id(*first.definition);
              const ContentId& second_id = definition_id(*second.definition);
              if (first_id != second_id)
                return first_id < second_id;
              return first.owner->id < second.owner->id;
            });
  if (base_entries.size() > limits.max_total_definitions)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                               "Resolution exceeds total definition limit of " +
                                 std::to_string(limits.max_total_definitions));
  }
  for (std::size_t index = 1; index < base_entries.size(); ++index)
  {
    const ContentId& first_id = definition_id(*base_entries[index - 1].definition);
    const ContentId& second_id = definition_id(*base_entries[index].definition);
    if (first_id == second_id)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.duplicate_definition",
                                 "Content identity '" + second_id.canonical() + "' is defined by both package '" +
                                   base_entries[index - 1].owner->id.value() + "' (contributor '" +
                                   base_entries[index - 1].owner->contributor.value() + "') and package '" +
                                   base_entries[index].owner->id.value() + "' (contributor '" +
                                   base_entries[index].owner->contributor.value() + "')");
    }
  }

  BaseMap base_map;
  for (const BaseEntry& entry : base_entries)
    base_map.emplace(definition_id(*entry.definition), entry);

  std::size_t total_references = 0;
  std::vector<ReferenceSite> sites;
  for (const BaseEntry& entry : base_entries)
  {
    sites.clear();
    collect_definition_references(*entry.definition, sites);
    for (std::size_t reference_count = 0; reference_count < sites.size(); ++reference_count)
    {
      if (total_references >= limits.max_total_references)
      {
        return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                   "Resolution exceeds content reference limit of " +
                                     std::to_string(limits.max_total_references));
      }
      ++total_references;
    }
  }
  for (const ContentPackage* package : order)
  {
    for (const ContentOperation& operation : package->operations)
    {
      sites.clear();
      collect_operation_references(operation, sites);
      for (std::size_t reference_count = 0; reference_count < sites.size(); ++reference_count)
      {
        if (total_references >= limits.max_total_references)
        {
          return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                     "Resolution exceeds content reference limit of " +
                                       std::to_string(limits.max_total_references));
        }
        ++total_references;
      }
    }
  }

  ClosureMap closures;
  std::function<const std::set<PackageId>&(const PackageId&)> closure_of =
    [&](const PackageId& package_id) -> const std::set<PackageId>&
  {
    const auto existing = closures.find(package_id);
    if (existing != closures.end())
      return existing->second;
    auto [iterator, inserted] = closures.emplace(package_id, std::set<PackageId>{});
    (void)inserted;
    const ContentPackage* package = catalog.find(package_id);
    if (package == nullptr)
      return iterator->second;
    for (const PackageDependency& dependency : package->dependencies)
    {
      if (catalog.find(dependency.id) == nullptr)
        continue;
      iterator->second.insert(dependency.id);
      const std::set<PackageId>& transitive = closure_of(dependency.id);
      iterator->second.insert(transitive.begin(), transitive.end());
    }
    return iterator->second;
  };
  for (const ContentPackage* package : order)
    static_cast<void>(closure_of(package->id));

  for (const BaseEntry& entry : base_entries)
  {
    const ContentId& id = definition_id(*entry.definition);
    sites.clear();
    collect_definition_references(*entry.definition, sites);
    for (const ReferenceSite& site : sites)
    {
      const core::Status reference_status =
        validate_reference_semantics(site, id, *entry.owner, false, base_map, closures, limits);
      if (!reference_status)
        return reference_status;
    }
  }

  std::map<ContentId, std::vector<Modifier>> modifiers;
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
      if (!operation->target.valid())
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                                   "Package '" + package->id.value() +
                                     "' declares an operation with an invalid target identity");
      }
      const auto target_iterator = base_map.find(operation->target);
      if (target_iterator == base_map.end())
      {
        return core::Status::error(core::ErrorCategory::validation, "content.operation_target_missing",
                                   "Package '" + package->id.value() + "' (contributor '" +
                                     package->contributor.value() + "') operation '" +
                                     to_string(operation_kind(operation->action)) +
                                     "' targets unknown content identity '" + operation->target.canonical() + "'");
      }
      const BaseEntry& target = target_iterator->second;
      if (target.owner->id == package->id)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.composition_conflict",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() +
            "') cannot apply operation '" + to_string(operation_kind(operation->action)) + "' to its own definition '" +
            operation->target.canonical() + "'; composition must target a visible dependency definition");
      }
      const std::set<PackageId>& closure = closure_of(package->id);
      if (!closure.contains(target.owner->id))
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_not_visible",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() + "') operation '" +
            to_string(operation_kind(operation->action)) + "' targets '" + operation->target.canonical() +
            "' owned by package '" + target.owner->id.value() + "' which is not visible through declared dependencies");
      }
      const std::string_view expected_family = action_family_name(operation->action);
      const std::string_view target_family = definition_family_name(*target.definition);
      if (!expected_family.empty() && expected_family != target_family)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_family_mismatch",
          "Package '" + package->id.value() + "' operation '" + to_string(operation_kind(operation->action)) +
            "' on '" + operation->target.canonical() + "' supplies family '" + std::string(expected_family) +
            "' but the target definition family is '" + std::string(target_family) + "'");
      }
      sites.clear();
      collect_operation_references(*operation, sites);
      for (const ReferenceSite& site : sites)
      {
        const core::Status reference_status =
          validate_reference_semantics(site, operation->target, *package, true, base_map, closures, limits);
        if (!reference_status)
          return reference_status;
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
        if (package_ordered(closures, entries[first].package->id, entries[second].package->id))
          continue;
        return core::Status::error(
          core::ErrorCategory::validation, "content.composition_conflict",
          "Composition conflict on '" + target.canonical() + "': package '" + entries[first].package->id.value() +
            "' (contributor '" + entries[first].package->contributor.value() + "', operation '" +
            to_string(operation_kind(entries[first].operation->action)) + "') and package '" +
            entries[second].package->id.value() + "' (contributor '" + entries[second].package->contributor.value() +
            "', operation '" + to_string(operation_kind(entries[second].operation->action)) +
            "') are not ordered by a dependency relationship");
      }
    }
  }

  std::map<ContentId, WorkingRecord> working;
  for (const BaseEntry& entry : base_entries)
  {
    if (limits.max_history_entries_per_definition == 0u)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                 "Composition history for '" + definition_id(*entry.definition).canonical() +
                                   "' exceeds the configured limit of 0 entries; the base add requires one entry");
    }
    WorkingRecord record;
    record.definition = *entry.definition;
    record.status = DefinitionStatus::resolved;
    record.history.push_back(CompositionHistoryEntry{entry.owner->contributor, entry.owner->id, entry.owner->version,
                                                     CompositionHistoryOperation::add});
    working.emplace(definition_id(*entry.definition), std::move(record));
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
      if (record.status != DefinitionStatus::resolved)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_target_unavailable",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() + "') operation '" +
            to_string(operation_kind(operation->action)) + "' cannot target '" + operation->target.canonical() +
            "' because the target is already " + to_string(record.status) + " by composition history");
      }
      if (record.history.size() >= limits.max_history_entries_per_definition)
      {
        return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                   "Composition history for '" + operation->target.canonical() +
                                     "' exceeds the configured limit of " +
                                     std::to_string(limits.max_history_entries_per_definition) + " entries");
      }

      bool compatible = true;
      if (const auto* trait_replacement = std::get_if<SyntheticTraitReplacement>(&operation->action))
      {
        auto* current = std::get_if<SyntheticTraitDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = trait_replacement->label;
          current->magnitude = trait_replacement->magnitude;
        }
      }
      else if (const auto* option_replacement = std::get_if<SyntheticOptionReplacement>(&operation->action))
      {
        auto* current = std::get_if<SyntheticOptionDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = option_replacement->label;
          current->value = option_replacement->value;
          current->trait = option_replacement->trait;
        }
      }
      else if (const auto* trait_overlay = std::get_if<SyntheticTraitOverlay>(&operation->action))
      {
        auto* current = std::get_if<SyntheticTraitDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (trait_overlay->label.has_value())
            current->label = *trait_overlay->label;
          if (trait_overlay->magnitude.has_value())
            current->magnitude = *trait_overlay->magnitude;
        }
      }
      else if (const auto* option_overlay = std::get_if<SyntheticOptionOverlay>(&operation->action))
      {
        auto* current = std::get_if<SyntheticOptionDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (option_overlay->label.has_value())
            current->label = *option_overlay->label;
          if (option_overlay->value.has_value())
            current->value = *option_overlay->value;
          if (option_overlay->clear_trait)
            current->trait.reset();
          else if (option_overlay->set_trait.has_value())
            current->trait = option_overlay->set_trait;
        }
      }
      else if (const auto* campaign_replacement = std::get_if<CampaignDefinitionReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = campaign_replacement->label;
          current->description = campaign_replacement->description;
          current->profile_name = campaign_replacement->profile_name;
          current->root_packages = campaign_replacement->root_packages;
          current->bootstrap = campaign_replacement->bootstrap;
        }
      }
      else if (const auto* bootstrap_replacement = std::get_if<CampaignBootstrapReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignBootstrapDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = bootstrap_replacement->label;
          current->initial_stage = bootstrap_replacement->initial_stage;
          current->field_world = bootstrap_replacement->field_world;
          current->presentation = bootstrap_replacement->presentation;
          current->initial_counters = bootstrap_replacement->initial_counters;
          current->initial_flags = bootstrap_replacement->initial_flags;
        }
      }
      else if (const auto* counter_replacement = std::get_if<CampaignCounterReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignCounterDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = counter_replacement->label;
          current->minimum = counter_replacement->minimum;
          current->maximum = counter_replacement->maximum;
          current->initial_value = counter_replacement->initial_value;
        }
      }
      else if (const auto* flag_replacement = std::get_if<CampaignFlagReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignFlagDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
          current->label = flag_replacement->label;
      }
      else if (const auto* stage_replacement = std::get_if<CampaignStageReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignStageDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = stage_replacement->label;
          current->description = stage_replacement->description;
          current->transitions = stage_replacement->transitions;
        }
      }
      else if (const auto* outcome_replacement = std::get_if<CampaignOutcomeReplacement>(&operation->action))
      {
        auto* current = std::get_if<CampaignOutcomeDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = outcome_replacement->label;
          current->description = outcome_replacement->description;
          current->success = outcome_replacement->success;
        }
      }
      else if (const auto* stage_overlay = std::get_if<CampaignStageOverlay>(&operation->action))
      {
        auto* current = std::get_if<CampaignStageDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (stage_overlay->label.has_value())
            current->label = *stage_overlay->label;
          if (stage_overlay->description.has_value())
            current->description = *stage_overlay->description;
          if (stage_overlay->transitions.has_value())
            current->transitions = *stage_overlay->transitions;
        }
      }
      else if (const auto* outcome_overlay = std::get_if<CampaignOutcomeOverlay>(&operation->action))
      {
        auto* current = std::get_if<CampaignOutcomeDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (outcome_overlay->label.has_value())
            current->label = *outcome_overlay->label;
          if (outcome_overlay->description.has_value())
            current->description = *outcome_overlay->description;
          if (outcome_overlay->success.has_value())
            current->success = *outcome_overlay->success;
        }
      }
      else if (const auto* script_replacement = std::get_if<ScriptDefinitionReplacement>(&operation->action))
      {
        auto* current = std::get_if<ScriptDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = script_replacement->label;
          current->description = script_replacement->description;
          current->source = script_replacement->source;
          current->entry = script_replacement->entry;
          current->host_api_version = script_replacement->host_api_version;
          current->requested_capabilities = script_replacement->requested_capabilities;
        }
      }
      else if (const auto* event_replacement = std::get_if<EventDefinitionReplacement>(&operation->action))
      {
        auto* current = std::get_if<EventDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = event_replacement->label;
          current->description = event_replacement->description;
          current->trigger = event_replacement->trigger;
          current->context = event_replacement->context;
          current->script = event_replacement->script;
        }
      }
      else if (const auto* field_replacement = std::get_if<FieldWorldReplacement>(&operation->action))
      {
        auto* current = std::get_if<FieldWorldDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = field_replacement->world;
          current->id = id;
        }
      }
      else if (const auto* visual_replacement = std::get_if<PresentationVisualReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationVisualDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = visual_replacement->visual;
          current->id = id;
        }
      }
      else if (const auto* animation_replacement = std::get_if<PresentationAnimationReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationAnimationDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = animation_replacement->animation;
          current->id = id;
        }
      }
      else if (const auto* scene_replacement = std::get_if<PresentationSceneReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationSceneDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = scene_replacement->scene;
          current->id = id;
        }
      }
      else if (const auto* font_replacement = std::get_if<PresentationFontReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationFontDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = font_replacement->font;
          current->id = id;
        }
      }
      else if (const auto* text_replacement = std::get_if<PresentationTextReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationTextDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = text_replacement->text;
          current->id = id;
        }
      }
      else if (const auto* ui_replacement = std::get_if<PresentationUiReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationUiDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = ui_replacement->ui;
          current->id = id;
        }
      }
      else if (const auto* audio_replacement = std::get_if<PresentationAudioReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationAudioDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = audio_replacement->audio;
          current->id = id;
        }
      }
      else if (const auto* cue_replacement = std::get_if<PresentationCueReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationCueDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = cue_replacement->cue;
          current->id = id;
        }
      }
      else if (const auto* show_replacement = std::get_if<PresentationShowReplacement>(&operation->action))
      {
        auto* current = std::get_if<PresentationShowDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = show_replacement->show;
          current->id = id;
        }
      }
      else if (const auto* battle_replacement = std::get_if<BattleProfileReplacement>(&operation->action))
      {
        auto* current = std::get_if<BattleProfileDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          const ContentId id = current->id;
          *current = battle_replacement->profile;
          current->id = id;
        }
      }
      else if (std::holds_alternative<DisableOperation>(operation->action))
      {
        record.status = DefinitionStatus::disabled;
      }
      else
      {
        record.status = DefinitionStatus::removed;
      }
      if (!compatible)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_family_mismatch",
          "Package '" + package->id.value() + "' operation '" + to_string(operation_kind(operation->action)) +
            "' on '" + operation->target.canonical() + "' does not match the current definition family '" +
            std::string(definition_family_name(record.definition)) + "'");
      }
      record.history.push_back(CompositionHistoryEntry{package->contributor, package->id, package->version,
                                                       history_operation(operation_kind(operation->action))});
    }
  }

  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::resolved)
      continue;
    sites.clear();
    collect_definition_references(record.definition, sites);
    for (const ReferenceSite& site : sites)
    {
      const ContentId& target_id = site.reference->target;
      const auto target_iterator = working.find(target_id);
      if (target_iterator == working.end())
      {
        return core::Status::error(core::ErrorCategory::validation, "content.reference_unresolved",
                                   "Resolved definition '" + id.canonical() + "' references '" + target_id.canonical() +
                                     "' which is not defined");
      }
      if (target_iterator->second.status == DefinitionStatus::disabled)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.reference_disabled",
                                   "Resolved definition '" + id.canonical() + "' references '" + target_id.canonical() +
                                     "' which was disabled by composition");
      }
      if (target_iterator->second.status == DefinitionStatus::removed)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.reference_removed",
                                   "Resolved definition '" + id.canonical() + "' references '" + target_id.canonical() +
                                     "' which was removed by composition");
      }
    }
  }

  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::resolved)
      continue;
    const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&record.definition);
    if (bootstrap == nullptr)
      continue;
    for (const CampaignCounterInitial& entry : bootstrap->initial_counters)
    {
      const auto target_iterator = working.find(entry.counter.target);
      if (target_iterator == working.end())
        continue;
      const auto* counter = std::get_if<CampaignCounterDefinition>(&target_iterator->second.definition);
      if (counter == nullptr)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                                   "Bootstrap '" + id.canonical() + "' initial counter '" +
                                     entry.counter.target.canonical() + "' does not resolve to a campaign counter");
      }
      if (entry.value < counter->minimum || entry.value > counter->maximum)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                                   "Bootstrap '" + id.canonical() + "' initial value " + std::to_string(entry.value) +
                                     " is outside the range of counter '" + entry.counter.target.canonical() + "'");
      }
    }
  }

  std::map<std::string, ContentId> resolved_triggers;
  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::resolved)
      continue;
    const auto* event = std::get_if<EventDefinition>(&record.definition);
    if (event == nullptr)
      continue;
    const auto [existing, inserted] = resolved_triggers.emplace(event->trigger, id);
    if (!inserted)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.duplicate_event_trigger",
                                 "Resolved event definitions '" + existing->second.canonical() + "' and '" +
                                   id.canonical() + "' share trigger '" + event->trigger + "'");
    }
  }

  std::map<std::string, ContentId> resolved_text_keys;
  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::resolved)
      continue;
    const auto* text = std::get_if<PresentationTextDefinition>(&record.definition);
    if (text == nullptr)
      continue;
    const auto [existing, inserted] = resolved_text_keys.emplace(text->key, id);
    if (!inserted)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.duplicate_presentation_text_key",
                                 "Resolved presentation text definitions '" + existing->second.canonical() + "' and '" +
                                   id.canonical() + "' share message key '" + text->key + "'");
    }
  }

  std::vector<ResolvedPackageRecord> package_records;
  package_records.reserve(order.size());
  for (const ContentPackage* package : order)
  {
    ResolvedPackageRecord record;
    record.id = package->id;
    record.version = package->version;
    record.contributor = package->contributor;
    record.owned_namespaces = package->owned_namespaces;
    std::sort(record.owned_namespaces.begin(), record.owned_namespaces.end());
    std::vector<PackageDependency> dependencies = package->dependencies;
    std::sort(dependencies.begin(), dependencies.end(),
              [](const PackageDependency& first, const PackageDependency& second) { return first.id < second.id; });
    record.dependencies.reserve(dependencies.size());
    for (const PackageDependency& dependency : dependencies)
    {
      record.dependencies.push_back(ResolvedDependencyRecord{dependency.id, dependency.constraint, dependency.optional,
                                                             catalog.find(dependency.id) != nullptr});
    }
    record.source_origin = package->source_origin;
    package_records.push_back(std::move(record));
  }

  std::vector<ResolvedDefinition> resolved_definitions;
  std::vector<DefinitionProvenance> provenance_records;
  resolved_definitions.reserve(working.size());
  provenance_records.reserve(working.size());
  for (const auto& [id, record] : working)
  {
    provenance_records.push_back(DefinitionProvenance{id, record.status, record.history});
    if (record.status == DefinitionStatus::resolved)
      resolved_definitions.push_back(ResolvedDefinition{record.definition, record.history});
  }

  std::string semantic_text;
  semantic_text += "ct-content-semantic-v1\n";
  semantic_text += "definitions=" + std::to_string(resolved_definitions.size()) + "\n";
  for (const ResolvedDefinition& definition : resolved_definitions)
    append_definition_line(semantic_text, definition.definition);

  std::string provenance_text;
  provenance_text += "ct-content-trace-v1\n";
  provenance_text += "profile=";
  core::append_canonical_text(provenance_text, profile.name);
  provenance_text += "\n";
  provenance_text += "packages=" + std::to_string(package_records.size()) + "\n";
  for (const ResolvedPackageRecord& package : package_records)
  {
    provenance_text += "package id=";
    core::append_canonical_text(provenance_text, package.id.value());
    provenance_text += " version=";
    core::append_canonical_text(provenance_text, package.version.canonical());
    provenance_text += " contributor=";
    core::append_canonical_text(provenance_text, package.contributor.value());
    provenance_text += " namespaces=";
    for (std::size_t index = 0; index < package.owned_namespaces.size(); ++index)
    {
      if (index != 0u)
        provenance_text += ',';
      core::append_canonical_text(provenance_text, package.owned_namespaces[index].value());
    }
    provenance_text += " origin=";
    if (package.source_origin.has_value())
    {
      core::append_canonical_text(provenance_text, package.source_origin->kind);
      provenance_text += ':';
      core::append_canonical_text(provenance_text, package.source_origin->locator);
    }
    else
    {
      provenance_text += "none";
    }
    provenance_text += "\n";
    for (const ResolvedDependencyRecord& dependency : package.dependencies)
    {
      provenance_text += "dependency package=";
      core::append_canonical_text(provenance_text, package.id.value());
      provenance_text += " target=";
      core::append_canonical_text(provenance_text, dependency.id.value());
      provenance_text += " constraint=";
      core::append_canonical_text(provenance_text, dependency.constraint.canonical());
      provenance_text += " optional=";
      provenance_text += dependency.optional ? "1" : "0";
      provenance_text += " selected=";
      provenance_text += dependency.selected ? "1" : "0";
      provenance_text += "\n";
    }
  }
  provenance_text += "definitions=" + std::to_string(resolved_definitions.size()) + "\n";
  for (const ResolvedDefinition& definition : resolved_definitions)
    append_definition_line(provenance_text, definition.definition);
  provenance_text += "composition=" + std::to_string(provenance_records.size()) + "\n";
  for (const DefinitionProvenance& record : provenance_records)
  {
    provenance_text += "composition id=";
    core::append_canonical_text(provenance_text, record.id.canonical());
    provenance_text += " status=";
    provenance_text += to_string(record.status);
    provenance_text += "\n";
    for (std::size_t index = 0; index < record.history.size(); ++index)
    {
      const CompositionHistoryEntry& entry = record.history[index];
      provenance_text += "history id=";
      core::append_canonical_text(provenance_text, record.id.canonical());
      provenance_text += " index=" + std::to_string(index);
      provenance_text += " contributor=";
      core::append_canonical_text(provenance_text, entry.contributor.value());
      provenance_text += " package=";
      core::append_canonical_text(provenance_text, entry.package.value());
      provenance_text += " version=";
      core::append_canonical_text(provenance_text, entry.version.canonical());
      provenance_text += " operation=";
      provenance_text += to_string(entry.operation);
      provenance_text += "\n";
    }
  }

  auto result = std::shared_ptr<const ResolvedContent>(
    new ResolvedContent(profile.name, std::move(package_records), std::move(resolved_definitions),
                        std::move(provenance_records), std::move(semantic_text), std::move(provenance_text)));
  out = std::move(result);
  return core::Status::ok();
}

} // namespace ct::content
