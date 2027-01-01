// Private canonical authored-content serialization helpers for logical presentation families.
// Included inside the anonymous namespace of authored_content.cpp after append_quoted/append_line.

void emit_presentation_requirements(const std::vector<ct::content::PresentationCapabilityRequirement>& requirements,
                                    std::string& out, std::string_view indent)
{
  for (const ct::content::PresentationCapabilityRequirement& requirement : requirements)
  {
    out += indent;
    out += "requirement " + requirement.capability + " " + std::to_string(requirement.min_version);
    if (!requirement.fallback_capability.empty())
      out += " " + requirement.fallback_capability + " " + std::to_string(requirement.fallback_version);
    out.push_back('\n');
  }
}

void emit_optional_reference(const char* keyword, const std::optional<ct::content::ContentReference>& reference,
                             std::string& out, std::string_view indent)
{
  if (!reference.has_value())
    return;
  out += indent;
  out += keyword;
  out += " " + reference->target.canonical() + "\n";
}

core::Status emit_presentation_payload(const ct::content::PresentationVisualDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "kind " + ct::content::to_string(definition.kind) + "\n";
  out += pad + "width " + std::to_string(definition.width) + "\n";
  out += pad + "height " + std::to_string(definition.height) + "\n";
  out += pad + "color_mode " + ct::content::to_string(definition.color_mode) + "\n";
  for (const std::string& color : definition.palette)
    out += pad + "palette " + color + "\n";
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationAnimationDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += definition.loop ? pad + "loop true\n" : pad + "loop false\n";
  for (const ct::content::PresentationAnimationFrame& frame : definition.frames)
    out += pad + "frame " + frame.visual.target.canonical() + " " + std::to_string(frame.hold_ticks) + "\n";
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationSceneDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  if (definition.backdrop_color != "000000")
    out += pad + "backdrop " + definition.backdrop_color + "\n";
  out += pad + "camera " + std::to_string(definition.camera.x) + " " + std::to_string(definition.camera.y) + " " +
         std::to_string(definition.camera.zoom) + " " + std::to_string(definition.camera.viewport_x) + " " +
         std::to_string(definition.camera.viewport_y) + " " + std::to_string(definition.camera.viewport_width) + " " +
         std::to_string(definition.camera.viewport_height) + "\n";
  out += pad + "transition " + ct::content::to_string(definition.transition.kind) + " " +
         std::to_string(definition.transition.ticks) + "\n";
  emit_presentation_requirements(definition.requirements, out, pad);
  for (const ct::content::PresentationLayerDefinition& layer : definition.layers)
  {
    out += pad + "layer " + layer.name + "\n";
    const std::string inner = pad + "  ";
    if (layer.visual.has_value())
      out += inner + "visual " + layer.visual->target.canonical() + "\n";
    if (layer.animation.has_value())
      out += inner + "animation " + layer.animation->target.canonical() + "\n";
    out += inner + "position " + std::to_string(layer.x) + " " + std::to_string(layer.y) + "\n";
    out += inner + "order " + std::to_string(layer.order) + "\n";
    out += inner + "opacity " + std::to_string(layer.opacity) + "\n";
    out += inner + "parallax " + std::to_string(layer.parallax) + "\n";
    out += layer.visible ? inner + "visible true\n" : inner + "visible false\n";
    out += inner + "blend " + ct::content::to_string(layer.blend) + "\n";
    if (layer.effect != ct::content::PresentationEffectKind::none)
    {
      out += inner + "effect " + ct::content::to_string(layer.effect);
      if (layer.effect_param1 != 0 || layer.effect_param2 != 0)
        out += " " + std::to_string(layer.effect_param1) + " " + std::to_string(layer.effect_param2);
      out.push_back('\n');
    }
    if (layer.has_clip)
      out += inner + "clip " + std::to_string(layer.clip_x) + " " + std::to_string(layer.clip_y) + " " +
             std::to_string(layer.clip_width) + " " + std::to_string(layer.clip_height) + "\n";
    out += pad + "end\n";
  }
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationFontDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "family " + definition.family + "\n";
  out += pad + "style " + definition.style + "\n";
  out += definition.proportional ? pad + "proportional true\n" : pad + "proportional false\n";
  if (definition.ascent != 0)
    out += pad + "ascent " + std::to_string(definition.ascent) + "\n";
  if (definition.descent != 0)
    out += pad + "descent " + std::to_string(definition.descent) + "\n";
  for (const ct::content::PresentationGlyphRange& range : definition.glyph_ranges)
    out += pad + "glyph " + std::to_string(range.first) + " " + std::to_string(range.last) + "\n";
  emit_optional_reference("fallback", definition.fallback, out, pad);
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationTextDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "key " + definition.key + "\n";
  out += pad + "family " + ct::content::to_string(definition.execution_family) + "\n";
  out += pad + "default_locale " + definition.default_locale + "\n";
  out += pad + "default_text ";
  append_quoted(out, definition.default_text);
  out.push_back('\n');
  if (!definition.fallback_locale.empty())
    out += pad + "fallback_locale " + definition.fallback_locale + "\n";
  for (const ct::content::PresentationTextEntry& entry : definition.entries)
  {
    out += pad + "entry " + entry.locale + " ";
    append_quoted(out, entry.text);
    out.push_back('\n');
  }
  out +=
    pad + "font " + (definition.font.has_value() ? definition.font->target.canonical() : std::string("none")) + "\n";
  if (definition.alignment != "left")
    out += pad + "alignment " + definition.alignment + "\n";
  if (definition.max_width != 256)
    out += pad + "max_width " + std::to_string(definition.max_width) + "\n";
  if (definition.max_lines != 4)
    out += pad + "max_lines " + std::to_string(definition.max_lines) + "\n";
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationUiDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out +=
    pad + "initial_focus " + (definition.initial_focus.empty() ? std::string("none") : definition.initial_focus) + "\n";
  emit_presentation_requirements(definition.requirements, out, pad);
  for (const ct::content::PresentationUiElementDefinition& element : definition.elements)
  {
    out += pad + "element " + element.name + "\n";
    const std::string inner = pad + "  ";
    out += inner + "kind " + element.kind + "\n";
    out += inner + "rect " + std::to_string(element.x) + " " + std::to_string(element.y) + " " +
           std::to_string(element.width) + " " + std::to_string(element.height) + "\n";
    out += inner + "order " + std::to_string(element.order) + "\n";
    out += element.visible ? inner + "visible true\n" : inner + "visible false\n";
    out += element.focusable ? inner + "focusable true\n" : inner + "focusable false\n";
    if (!element.action.empty())
      out += inner + "action " + element.action + "\n";
    out += inner + "text " + (element.text.has_value() ? element.text->target.canonical() : std::string("none")) + "\n";
    out += inner + "visual " + (element.visual.has_value() ? element.visual->target.canonical() : std::string("none")) +
           "\n";
    out += pad + "end\n";
  }
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationAudioDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "kind " + ct::content::to_string(definition.kind) + "\n";
  out += pad + "representation " + ct::content::to_string(definition.representation) + "\n";
  out += pad + "loop " + std::string(definition.loop ? "true" : "false") + "\n";
  if (definition.representation == ct::content::PresentationAudioRepresentation::sequence)
  {
    out += pad + "tempo " + std::to_string(definition.tempo) + "\n";
    out += pad + "loop_start " + std::to_string(definition.loop_start) + "\n";
    out += pad + "loop_end " + std::to_string(definition.loop_end) + "\n";
    for (const ct::content::PresentationAudioStep& step : definition.steps)
      out += pad + "step " + std::to_string(step.tick) + " " + std::to_string(step.tone) + " " +
             std::to_string(step.duration_ticks) + " " + std::to_string(step.gain) + "\n";
  }
  else
  {
    out += pad + "sample_frames " + std::to_string(definition.sample_frames) + "\n";
  }
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationCueDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  for (const ct::content::PresentationCueEntry& entry : definition.entries)
  {
    out += pad + "entry " + std::to_string(entry.tick) + " " + ct::content::to_string(entry.action) + " " +
           (entry.audio.has_value() ? entry.audio->target.canonical() : std::string("none")) + " " +
           std::to_string(entry.gain) + " " + std::to_string(entry.duration_ticks) + " " +
           (entry.loop ? "true" : "false") + "\n";
  }
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

core::Status emit_presentation_payload(const ct::content::PresentationShowDefinition& definition, std::string& out,
                                       std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "scene " + definition.scene.target.canonical() + "\n";
  out += pad + "ui " + definition.ui.target.canonical() + "\n";
  out += pad + "cue " + definition.cue.target.canonical() + "\n";
  for (const ct::content::ContentReference& text : definition.texts)
    out += pad + "text " + text.target.canonical() + "\n";
  emit_optional_reference("font", definition.font, out, pad);
  out += pad + "default_locale " + definition.default_locale + "\n";
  out += pad + "fallback_locale " + definition.fallback_locale + "\n";
  emit_presentation_requirements(definition.requirements, out, pad);
  return core::Status::ok();
}

// Overload used by definition and replacement branches.
template <typename PresentationDefinition>
core::Status emit_presentation_definition_payload(const PresentationDefinition& definition, std::string& out)
{
  return emit_presentation_payload(definition, out, "  ");
}
