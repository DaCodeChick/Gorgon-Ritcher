// Private canonical authored-content serialization helpers for logical presentation families.
// Included inside the anonymous namespace of authored_content.cpp after AppendQuoted/AppendLine.

void EmitPresentationRequirements(const std::vector<CT::Content::PresentationCapabilityRequirement>& requirements,
                                  std::string& out, std::string_view indent)
{
  for (const CT::Content::PresentationCapabilityRequirement& requirement : requirements)
  {
    out += indent;
    out += "requirement " + requirement.capability + " " + std::to_string(requirement.minVersion);
    if (!requirement.fallbackCapability.empty())
      out += " " + requirement.fallbackCapability + " " + std::to_string(requirement.fallbackVersion);
    out.push_back('\n');
  }
}

void EmitOptionalReference(const char* keyword, const std::optional<CT::Content::ContentReference>& reference,
                           std::string& out, std::string_view indent)
{
  if (!reference.has_value())
    return;
  out += indent;
  out += keyword;
  out += " " + reference->target.Canonical() + "\n";
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationVisualDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "kind " + CT::Content::ToString(definition.kind) + "\n";
  out += pad + "width " + std::to_string(definition.width) + "\n";
  out += pad + "height " + std::to_string(definition.height) + "\n";
  out += pad + "color_mode " + CT::Content::ToString(definition.colorMode) + "\n";
  for (const std::string& color : definition.palette)
    out += pad + "palette " + color + "\n";
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationAnimationDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += definition.loop ? pad + "loop true\n" : pad + "loop false\n";
  for (const CT::Content::PresentationAnimationFrame& frame : definition.frames)
    out += pad + "frame " + frame.visual.target.Canonical() + " " + std::to_string(frame.holdTicks) + "\n";
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationSceneDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  if (definition.backdropColor != "000000")
    out += pad + "backdrop " + definition.backdropColor + "\n";
  out += pad + "camera " + std::to_string(definition.camera.x) + " " + std::to_string(definition.camera.y) + " " +
         std::to_string(definition.camera.zoom) + " " + std::to_string(definition.camera.viewportX) + " " +
         std::to_string(definition.camera.viewportY) + " " + std::to_string(definition.camera.viewportWidth) + " " +
         std::to_string(definition.camera.viewportHeight) + "\n";
  out += pad + "transition " + CT::Content::ToString(definition.transition.kind) + " " +
         std::to_string(definition.transition.ticks) + "\n";
  EmitPresentationRequirements(definition.requirements, out, pad);
  for (const CT::Content::PresentationLayerDefinition& layer : definition.layers)
  {
    out += pad + "layer " + layer.name + "\n";
    const std::string inner = pad + "  ";
    if (layer.visual.has_value())
      out += inner + "visual " + layer.visual->target.Canonical() + "\n";
    if (layer.animation.has_value())
      out += inner + "animation " + layer.animation->target.Canonical() + "\n";
    out += inner + "position " + std::to_string(layer.x) + " " + std::to_string(layer.y) + "\n";
    out += inner + "order " + std::to_string(layer.order) + "\n";
    out += inner + "opacity " + std::to_string(layer.opacity) + "\n";
    out += inner + "parallax " + std::to_string(layer.parallax) + "\n";
    out += layer.visible ? inner + "visible true\n" : inner + "visible false\n";
    out += inner + "blend " + CT::Content::ToString(layer.blend) + "\n";
    if (layer.effect != CT::Content::PresentationEffectKind::None)
    {
      out += inner + "effect " + CT::Content::ToString(layer.effect);
      if (layer.effectParam1 != 0 || layer.effectParam2 != 0)
        out += " " + std::to_string(layer.effectParam1) + " " + std::to_string(layer.effectParam2);
      out.push_back('\n');
    }
    if (layer.hasClip)
      out += inner + "clip " + std::to_string(layer.clipX) + " " + std::to_string(layer.clipY) + " " +
             std::to_string(layer.clipWidth) + " " + std::to_string(layer.clipHeight) + "\n";
    out += pad + "end\n";
  }
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationFontDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "family " + definition.family + "\n";
  out += pad + "style " + definition.style + "\n";
  out += definition.proportional ? pad + "proportional true\n" : pad + "proportional false\n";
  if (definition.ascent != 0)
    out += pad + "ascent " + std::to_string(definition.ascent) + "\n";
  if (definition.descent != 0)
    out += pad + "descent " + std::to_string(definition.descent) + "\n";
  for (const CT::Content::PresentationGlyphRange& range : definition.glyphRanges)
    out += pad + "glyph " + std::to_string(range.first) + " " + std::to_string(range.last) + "\n";
  EmitOptionalReference("fallback", definition.fallback, out, pad);
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationTextDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "key " + definition.key + "\n";
  out += pad + "family " + CT::Content::ToString(definition.executionFamily) + "\n";
  out += pad + "default_locale " + definition.defaultLocale + "\n";
  out += pad + "default_text ";
  AppendQuoted(out, definition.defaultText);
  out.push_back('\n');
  if (!definition.fallbackLocale.empty())
    out += pad + "fallback_locale " + definition.fallbackLocale + "\n";
  for (const CT::Content::PresentationTextEntry& entry : definition.entries)
  {
    out += pad + "entry " + entry.locale + " ";
    AppendQuoted(out, entry.text);
    out.push_back('\n');
  }
  out +=
    pad + "font " + (definition.font.has_value() ? definition.font->target.Canonical() : std::string("none")) + "\n";
  if (definition.alignment != "left")
    out += pad + "alignment " + definition.alignment + "\n";
  if (definition.maxWidth != 256)
    out += pad + "max_width " + std::to_string(definition.maxWidth) + "\n";
  if (definition.maxLines != 4)
    out += pad + "max_lines " + std::to_string(definition.maxLines) + "\n";
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationUIDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out +=
    pad + "initial_focus " + (definition.initialFocus.empty() ? std::string("none") : definition.initialFocus) + "\n";
  EmitPresentationRequirements(definition.requirements, out, pad);
  for (const CT::Content::PresentationUIElementDefinition& element : definition.elements)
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
    out += inner + "text " + (element.text.has_value() ? element.text->target.Canonical() : std::string("none")) + "\n";
    out += inner + "visual " + (element.visual.has_value() ? element.visual->target.Canonical() : std::string("none")) +
           "\n";
    out += pad + "end\n";
  }
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationAudioDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "kind " + CT::Content::ToString(definition.kind) + "\n";
  out += pad + "representation " + CT::Content::ToString(definition.representation) + "\n";
  if (definition.representation == CT::Content::PresentationAudioRepresentation::Sequence)
  {
    out += pad + "loop " + std::string(definition.loop ? "true" : "false") + "\n";
    out += pad + "tempo " + std::to_string(definition.tempo) + "\n";
    out += pad + "loop_start " + std::to_string(definition.loopStart) + "\n";
    out += pad + "loop_end " + std::to_string(definition.loopEnd) + "\n";
    for (const CT::Content::PresentationAudioStep& step : definition.steps)
      out += pad + "step " + std::to_string(step.tick) + " " + std::to_string(step.tone) + " " +
             std::to_string(step.durationTicks) + " " + std::to_string(step.gain) + "\n";
  }
  else if (definition.representation == CT::Content::PresentationAudioRepresentation::Sample)
  {
    out += pad + "loop " + std::string(definition.loop ? "true" : "false") + "\n";
    out += pad + "sample_frames " + std::to_string(definition.sampleFrames) + "\n";
  }
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationCueDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  for (const CT::Content::PresentationCueEntry& entry : definition.entries)
  {
    out += pad + "entry " + std::to_string(entry.tick) + " " + CT::Content::ToString(entry.action) + " " +
           (entry.audio.has_value() ? entry.audio->target.Canonical() : std::string("none")) + " " +
           std::to_string(entry.gain) + " " + std::to_string(entry.durationTicks) + " " +
           (entry.loop ? "true" : "false") + "\n";
  }
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

Core::Status EmitPresentationPayload(const CT::Content::PresentationShowDefinition& definition, std::string& out,
                                     std::string_view indent)
{
  const std::string pad(indent);
  out += pad + "label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += pad + "description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += pad + "scene " + definition.scene.target.Canonical() + "\n";
  out += pad + "ui " + definition.ui.target.Canonical() + "\n";
  out += pad + "cue " + definition.cue.target.Canonical() + "\n";
  for (const CT::Content::ContentReference& text : definition.texts)
    out += pad + "text " + text.target.Canonical() + "\n";
  EmitOptionalReference("font", definition.font, out, pad);
  out += pad + "default_locale " + definition.defaultLocale + "\n";
  out += pad + "fallback_locale " + definition.fallbackLocale + "\n";
  EmitPresentationRequirements(definition.requirements, out, pad);
  return Core::Status::Ok();
}

// Overload used by definition and replacement branches.
template <typename PresentationDefinition>
Core::Status EmitPresentationDefinitionPayload(const PresentationDefinition& definition, std::string& out)
{
  return EmitPresentationPayload(definition, out, "  ");
}
