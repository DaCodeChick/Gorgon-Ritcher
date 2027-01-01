// Private authored-content parsing helpers for logical presentation families.
// Included inside the anonymous namespace of authored_content.cpp after the shared parser helpers.

core::Status parse_u32_positive(const Token& token, std::uint32_t& out, std::string& error)
{
  std::int64_t value = 0;
  if (!parse_i64(token, value, error))
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_field", error);
  if (value < 1 || value > std::numeric_limits<std::uint32_t>::max())
  {
    error = "expected a positive 32-bit integer";
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_field", error);
  }
  out = static_cast<std::uint32_t>(value);
  return core::Status::ok();
}

core::Status parse_presentation_requirement_line(const ParserContext& ctx, const Line& line,
                                                 const std::vector<Token>& tokens,
                                                 std::vector<ct::content::PresentationCapabilityRequirement>& out)
{
  if (tokens.size() != 3 && tokens.size() != 5)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       "field 'requirement' requires capability, version and optional fallback capability/version");
  for (const Token& token : tokens)
    if (token.quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                         "requirement tokens must be unquoted");
  ct::content::PresentationCapabilityRequirement requirement;
  requirement.capability = tokens[1].text;
  std::string int_error;
  core::Status status = parse_u32_positive(tokens[2], requirement.min_version, int_error);
  if (!status)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       int_error);
  if (tokens.size() == 5)
  {
    requirement.fallback_capability = tokens[3].text;
    status = parse_u32_positive(tokens[4], requirement.fallback_version, int_error);
    if (!status)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                         int_error);
  }
  out.push_back(std::move(requirement));
  return core::Status::ok();
}

core::Status parse_only_requirement_field(const ParserContext& ctx, const Line& line, const std::vector<Token>& tokens,
                                          std::vector<ct::content::PresentationCapabilityRequirement>& out,
                                          bool& handled)
{
  handled = tokens[0].text == "requirement";
  if (!handled)
    return core::Status::ok();
  return parse_presentation_requirement_line(ctx, line, tokens, out);
}

core::Status parse_presentation_visual_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                               ct::content::PresentationVisualDefinition& out)
{
  bool has_label = false;
  bool has_kind = false;
  bool has_width = false;
  bool has_height = false;
  bool has_color_mode = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation visual block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation visual field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "kind")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'kind' requires a visual kind token");
      const std::optional<ct::content::PresentationVisualKind> kind =
        ct::content::presentation_visual_kind_from_token(tokens[1].text);
      if (!kind.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation visual kind");
      if (has_kind)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'kind'");
      out.kind = *kind;
      has_kind = true;
    }
    else if (keyword == "width" || keyword == "height")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "width" ? has_width : has_height;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      std::string int_error;
      std::int32_t& target = keyword == "width" ? out.width : out.height;
      if (!parse_i32_token(tokens[1], target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      present = true;
    }
    else if (keyword == "color_mode")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'color_mode' requires indexed or true_color");
      const std::optional<ct::content::PresentationColorMode> mode =
        ct::content::presentation_color_mode_from_token(tokens[1].text);
      if (!mode.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation color mode");
      if (has_color_mode)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'color_mode'");
      out.color_mode = *mode;
      has_color_mode = true;
    }
    else if (keyword == "palette")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'palette' requires one rrggbb token");
      if (out.palette.size() >= ctx.limits->content_limits.max_presentation_palette)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation palette exceeds configured limit");
      out.palette.push_back(tokens[1].text);
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation visual keyword '" + keyword + "'");
    }
    ++index;
  }
  core::Status status = require_present(ctx, header_line, has_label, "label");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_kind, "kind");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_width, "width");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_height, "height");
  if (!status)
    return status;
  return require_present(ctx, header_line, has_color_mode, "color_mode");
}

core::Status parse_presentation_animation_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                                  ct::content::PresentationAnimationDefinition& out)
{
  bool has_label = false;
  bool has_loop = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation animation block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation animation field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "loop")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'loop' requires true or false");
      if (has_loop)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'loop'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], out.loop, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      has_loop = true;
    }
    else if (keyword == "frame")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'frame' requires visual identity and hold ticks");
      if (out.frames.size() >= ctx.limits->content_limits.max_presentation_animation_frames)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation animation exceeds configured frame limit");
      ct::content::PresentationAnimationFrame frame;
      core::Status status = reference_from_id(ct::content::kPresentationVisualFamily, tokens[1].text, frame.visual,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string int_error;
      if (!parse_i32_token(tokens[2], frame.hold_ticks, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      out.frames.push_back(frame);
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation animation keyword '" + keyword + "'");
    }
    ++index;
  }
  return require_present(ctx, header_line, has_label, "label");
}

core::Status parse_presentation_layer_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                              ct::content::PresentationLayerDefinition& out)
{
  bool has_visual = false;
  bool has_animation = false;
  bool has_position = false;
  bool has_order = false;
  bool has_opacity = false;
  bool has_parallax = false;
  bool has_visible = false;
  bool has_blend = false;
  bool has_effect = false;
  bool has_clip = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "layer block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a layer field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "visual" || keyword == "animation")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one content identity");
      bool& present = keyword == "visual" ? has_visual : has_animation;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate layer field '" + keyword + "'");
      const std::string_view family =
        keyword == "visual" ? ct::content::kPresentationVisualFamily : ct::content::kPresentationAnimationFamily;
      ct::content::ContentReference reference;
      core::Status status =
        reference_from_id(family, tokens[1].text, reference, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      if (keyword == "visual")
        out.visual = reference;
      else
        out.animation = reference;
      present = true;
    }
    else if (keyword == "position" || keyword == "clip")
    {
      const std::size_t expected = keyword == "position" ? 3u : 5u;
      if (tokens.size() != expected)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires " + std::to_string(expected - 1u) + " integers");
      std::int32_t values[4]{0, 0, 0, 0};
      std::string int_error;
      for (std::size_t offset = 1; offset < expected; ++offset)
        if (tokens[offset].quoted || !parse_i32_token(tokens[offset], values[offset - 1u], int_error))
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             int_error.empty() ? "expected integer coordinate" : int_error);
      if (keyword == "position")
      {
        if (has_position)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate layer field 'position'");
        out.x = values[0];
        out.y = values[1];
        has_position = true;
      }
      else
      {
        if (has_clip)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate layer field 'clip'");
        out.has_clip = true;
        out.clip_x = values[0];
        out.clip_y = values[1];
        out.clip_width = values[2];
        out.clip_height = values[3];
        has_clip = true;
      }
    }
    else if (keyword == "order" || keyword == "opacity" || keyword == "parallax")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "order" ? has_order : keyword == "opacity" ? has_opacity : has_parallax;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate layer field '" + keyword + "'");
      std::int32_t& target = keyword == "order" ? out.order : keyword == "opacity" ? out.opacity : out.parallax;
      std::string int_error;
      if (!parse_i32_token(tokens[1], target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      present = true;
    }
    else if (keyword == "visible")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'visible' requires true or false");
      if (has_visible)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate layer field 'visible'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], out.visible, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      has_visible = true;
    }
    else if (keyword == "blend")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'blend' requires alpha, add or multiply");
      const std::optional<ct::content::PresentationBlendMode> mode =
        ct::content::presentation_blend_mode_from_token(tokens[1].text);
      if (!mode.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation blend mode");
      if (has_blend)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate layer field 'blend'");
      out.blend = *mode;
      has_blend = true;
    }
    else if (keyword == "effect")
    {
      if (tokens.size() != 2 && tokens.size() != 4)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'effect' requires kind and optional two parameters");
      if (has_effect)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate layer field 'effect'");
      const std::optional<ct::content::PresentationEffectKind> kind =
        ct::content::presentation_effect_kind_from_token(tokens[1].text);
      if (!kind.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation effect kind");
      out.effect = *kind;
      if (tokens.size() == 4)
      {
        std::string int_error;
        if (tokens[2].quoted || tokens[3].quoted || !parse_i32_token(tokens[2], out.effect_param1, int_error) ||
            !parse_i32_token(tokens[3], out.effect_param2, int_error))
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "field 'effect' parameters must be integers");
      }
      has_effect = true;
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown layer field '" + keyword + "'");
    }
    ++index;
  }
  if (has_visual == has_animation)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "layer requires exactly one of 'visual' or 'animation'");
  return core::Status::ok();
}

core::Status parse_presentation_scene_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                              ct::content::PresentationSceneDefinition& out)
{
  bool has_label = false;
  bool has_camera = false;
  bool has_transition = false;
  bool has_backdrop = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation scene block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation scene field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "backdrop")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'backdrop' requires one rrggbb color token");
      if (has_backdrop)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'backdrop'");
      out.backdrop_color = tokens[1].text;
      has_backdrop = true;
    }
    else if (keyword == "camera")
    {
      if (tokens.size() != 8)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'camera' requires x y zoom viewport_x viewport_y width height");
      if (has_camera)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'camera'");
      std::int32_t values[7]{0, 0, 0, 0, 0, 0, 0};
      std::string int_error;
      for (std::size_t offset = 0; offset < 7u; ++offset)
        if (tokens[offset + 1u].quoted || !parse_i32_token(tokens[offset + 1u], values[offset], int_error))
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "field 'camera' requires seven integers");
      out.camera.x = values[0];
      out.camera.y = values[1];
      out.camera.zoom = values[2];
      out.camera.viewport_x = values[3];
      out.camera.viewport_y = values[4];
      out.camera.viewport_width = values[5];
      out.camera.viewport_height = values[6];
      has_camera = true;
    }
    else if (keyword == "transition")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'transition' requires kind and non-negative ticks");
      if (has_transition)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'transition'");
      const std::optional<ct::content::PresentationTransitionKind> kind =
        ct::content::presentation_transition_kind_from_token(tokens[1].text);
      if (!kind.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation transition kind");
      out.transition.kind = *kind;
      std::string int_error;
      if (!parse_i32_token(tokens[2], out.transition.ticks, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      has_transition = true;
    }
    else if (keyword == "layer")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "block 'layer' requires one local name");
      if (out.layers.size() >= ctx.limits->content_limits.max_presentation_scene_layers)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation scene exceeds configured layer limit");
      ct::content::PresentationLayerDefinition layer;
      layer.name = tokens[1].text;
      const std::size_t block_line = line.number;
      ++index;
      core::Status status = parse_presentation_layer_payload(ctx, index, block_line, layer);
      if (!status)
        return status;
      out.layers.push_back(std::move(layer));
      continue;
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation scene keyword '" + keyword + "'");
    }
    ++index;
  }
  return require_present(ctx, header_line, has_label, "label");
}

core::Status parse_presentation_font_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                             ct::content::PresentationFontDefinition& out)
{
  bool has_label = false;
  bool has_family = false;
  bool has_style = false;
  bool has_proportional = false;
  bool has_ascent = false;
  bool has_descent = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation font block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation font field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "family" || keyword == "style")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one token");
      bool& present = keyword == "family" ? has_family : has_style;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      (keyword == "family" ? out.family : out.style) = tokens[1].text;
      present = true;
    }
    else if (keyword == "proportional")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'proportional' requires true or false");
      if (has_proportional)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'proportional'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], out.proportional, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      has_proportional = true;
    }
    else if (keyword == "ascent" || keyword == "descent")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "ascent" ? has_ascent : has_descent;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      std::int32_t& target = keyword == "ascent" ? out.ascent : out.descent;
      std::string int_error;
      if (!parse_i32_token(tokens[1], target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      present = true;
    }
    else if (keyword == "glyph")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'glyph' requires first and last code point integers");
      if (out.glyph_ranges.size() >= ctx.limits->content_limits.max_presentation_glyph_ranges)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation font exceeds configured glyph range limit");
      std::int64_t first = 0;
      std::int64_t last = 0;
      std::string int_error;
      if (!parse_i64(tokens[1], first, int_error) || !parse_i64(tokens[2], last, int_error) || first < 0 || last < 0 ||
          first > 0x10FFFF || last > 0x10FFFF)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'glyph' requires valid Unicode code point bounds");
      out.glyph_ranges.push_back(
        ct::content::PresentationGlyphRange{static_cast<std::uint32_t>(first), static_cast<std::uint32_t>(last)});
    }
    else if (keyword == "fallback")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'fallback' requires 'none' or a font content identity");
      ct::content::ContentReference reference;
      core::Status status = reference_from_id(ct::content::kPresentationFontFamily, tokens[1].text, reference,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.fallback = reference;
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation font keyword '" + keyword + "'");
    }
    ++index;
  }
  core::Status status = require_present(ctx, header_line, has_label, "label");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_family, "family");
  if (!status)
    return status;
  return require_present(ctx, header_line, has_style, "style");
}

core::Status parse_presentation_text_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                             ct::content::PresentationTextDefinition& out)
{
  bool has_label = false;
  bool has_key = false;
  bool has_family = false;
  bool has_default_locale = false;
  bool has_default_text = false;
  bool has_alignment = false;
  bool has_max_width = false;
  bool has_max_lines = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation text block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation text field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "key")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'key' requires one lowercase message key token");
      if (has_key)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'key'");
      out.key = tokens[1].text;
      has_key = true;
    }
    else if (keyword == "family")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'family' requires menu, dialogue or help");
      const std::optional<ct::content::TextExecutionFamily> family =
        ct::content::text_execution_family_from_token(tokens[1].text);
      if (!family.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation text execution family");
      if (has_family)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'family'");
      out.execution_family = *family;
      has_family = true;
    }
    else if (keyword == "default_locale" || keyword == "fallback_locale" || keyword == "default_text" ||
             keyword == "alignment")
    {
      const bool is_text = keyword == "default_text";
      if (tokens.size() != 2 || tokens[1].quoted != is_text)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' has an invalid value form");
      if (keyword == "default_locale")
      {
        if (has_default_locale)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'default_locale'");
        out.default_locale = tokens[1].text;
        has_default_locale = true;
      }
      else if (keyword == "fallback_locale")
      {
        out.fallback_locale = tokens[1].text == "none" ? std::string{} : tokens[1].text;
      }
      else if (keyword == "default_text")
      {
        if (has_default_text)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'default_text'");
        out.default_text = tokens[1].text;
        has_default_text = true;
      }
      else
      {
        if (has_alignment)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'alignment'");
        out.alignment = tokens[1].text;
        has_alignment = true;
      }
    }
    else if (keyword == "entry")
    {
      if (tokens.size() != 3 || tokens[1].quoted || !tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'entry' requires locale token and quoted text");
      if (out.entries.size() >= ctx.limits->content_limits.max_presentation_text_entries)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation text exceeds configured localized entry limit");
      out.entries.push_back(ct::content::PresentationTextEntry{tokens[1].text, tokens[2].text});
    }
    else if (keyword == "font")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'font' requires one font content identity");
      if (tokens[1].text == "none")
      {
        out.font.reset();
      }
      else
      {
        ct::content::ContentReference reference;
        core::Status status = reference_from_id(ct::content::kPresentationFontFamily, tokens[1].text, reference,
                                                std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.font = reference;
      }
    }
    else if (keyword == "max_width" || keyword == "max_lines")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "max_width" ? has_max_width : has_max_lines;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      std::int32_t& target = keyword == "max_width" ? out.max_width : out.max_lines;
      std::string int_error;
      if (!parse_i32_token(tokens[1], target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      present = true;
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation text keyword '" + keyword + "'");
    }
    ++index;
  }
  core::Status status = require_present(ctx, header_line, has_label, "label");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_key, "key");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_family, "family");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_default_locale, "default_locale");
  if (!status)
    return status;
  return require_present(ctx, header_line, has_default_text, "default_text");
}

core::Status parse_presentation_ui_element_payload(const ParserContext& ctx, std::size_t& index,
                                                   std::size_t header_line,
                                                   ct::content::PresentationUiElementDefinition& out)
{
  bool has_kind = false;
  bool has_rect = false;
  bool has_order = false;
  bool has_visible = false;
  bool has_focusable = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "element block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an element field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "kind" || keyword == "action")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one token");
      if (keyword == "kind")
      {
        if (has_kind)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate element field 'kind'");
        out.kind = tokens[1].text;
        has_kind = true;
      }
      else
      {
        out.action = tokens[1].text == "none" ? std::string{} : tokens[1].text;
      }
    }
    else if (keyword == "rect")
    {
      if (tokens.size() != 5)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'rect' requires x y width height");
      if (has_rect)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate element field 'rect'");
      std::int32_t values[4]{0, 0, 0, 0};
      std::string int_error;
      for (std::size_t offset = 0; offset < 4u; ++offset)
        if (tokens[offset + 1u].quoted || !parse_i32_token(tokens[offset + 1u], values[offset], int_error))
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "field 'rect' requires four integers");
      out.x = values[0];
      out.y = values[1];
      out.width = values[2];
      out.height = values[3];
      has_rect = true;
    }
    else if (keyword == "order")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'order' requires one integer value");
      if (has_order)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate element field 'order'");
      std::string int_error;
      if (!parse_i32_token(tokens[1], out.order, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      has_order = true;
    }
    else if (keyword == "visible" || keyword == "focusable")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires true or false");
      bool& present = keyword == "visible" ? has_visible : has_focusable;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate element field '" + keyword + "'");
      std::string bool_error;
      bool& target = keyword == "visible" ? out.visible : out.focusable;
      if (!parse_bool_token(tokens[1], target, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      present = true;
    }
    else if (keyword == "text" || keyword == "visual")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires 'none' or a content identity");
      std::optional<ct::content::ContentReference>& target = keyword == "text" ? out.text : out.visual;
      if (tokens[1].text == "none")
      {
        target.reset();
      }
      else
      {
        const std::string_view family =
          keyword == "text" ? ct::content::kPresentationTextFamily : ct::content::kPresentationVisualFamily;
        ct::content::ContentReference reference;
        core::Status status =
          reference_from_id(family, tokens[1].text, reference, std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        target = reference;
      }
    }
    else
    {
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown element field '" + keyword + "'");
    }
    ++index;
  }
  return require_present(ctx, header_line, has_rect, "rect");
}

core::Status parse_presentation_ui_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                           ct::content::PresentationUiDefinition& out)
{
  bool has_label = false;
  bool has_initial_focus = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation UI block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation UI field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "initial_focus")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'initial_focus' requires 'none' or an element name");
      if (has_initial_focus)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'initial_focus'");
      out.initial_focus = tokens[1].text == "none" ? std::string{} : tokens[1].text;
      has_initial_focus = true;
    }
    else if (keyword == "element")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "block 'element' requires one local name");
      if (out.elements.size() >= ctx.limits->content_limits.max_presentation_ui_elements)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation UI exceeds configured element limit");
      ct::content::PresentationUiElementDefinition element;
      element.name = tokens[1].text;
      const std::size_t block_line = line.number;
      ++index;
      core::Status status = parse_presentation_ui_element_payload(ctx, index, block_line, element);
      if (!status)
        return status;
      out.elements.push_back(std::move(element));
      continue;
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation UI keyword '" + keyword + "'");
    }
    ++index;
  }
  return require_present(ctx, header_line, has_label, "label");
}

core::Status parse_presentation_audio_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                              ct::content::PresentationAudioDefinition& out)
{
  bool has_label = false;
  bool has_kind = false;
  bool has_representation = false;
  bool has_tempo = false;
  bool has_loop = false;
  bool has_loop_start = false;
  bool has_loop_end = false;
  bool has_sample_frames = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation audio block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation audio field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "kind" || keyword == "representation")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one token");
      if (keyword == "kind")
      {
        const std::optional<ct::content::PresentationAudioKind> kind =
          ct::content::presentation_audio_kind_from_token(tokens[1].text);
        if (!kind.has_value())
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "unknown presentation audio kind");
        if (has_kind)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'kind'");
        out.kind = *kind;
        has_kind = true;
      }
      else
      {
        const std::optional<ct::content::PresentationAudioRepresentation> representation =
          ct::content::presentation_audio_representation_from_token(tokens[1].text);
        if (!representation.has_value())
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "unknown presentation audio representation");
        if (has_representation)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'representation'");
        out.representation = *representation;
        has_representation = true;
      }
    }
    else if (keyword == "loop")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'loop' requires true or false");
      if (has_loop)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field 'loop'");
      std::string bool_error;
      if (!parse_bool_token(tokens[1], out.loop, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      has_loop = true;
    }
    else if (keyword == "tempo" || keyword == "loop_start" || keyword == "loop_end" || keyword == "sample_frames")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "tempo"        ? has_tempo
                      : keyword == "loop_start" ? has_loop_start
                      : keyword == "loop_end"   ? has_loop_end
                                                : has_sample_frames;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      std::int32_t& target = keyword == "tempo"        ? out.tempo
                             : keyword == "loop_start" ? out.loop_start
                             : keyword == "loop_end"   ? out.loop_end
                                                       : out.sample_frames;
      std::string int_error;
      if (!parse_i32_token(tokens[1], target, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      present = true;
    }
    else if (keyword == "step")
    {
      if (tokens.size() != 5)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'step' requires tick tone duration gain");
      if (out.steps.size() >= ctx.limits->content_limits.max_presentation_audio_steps)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation audio exceeds configured step limit");
      std::int32_t values[4]{0, 0, 0, 0};
      std::string int_error;
      for (std::size_t offset = 0; offset < 4u; ++offset)
        if (tokens[offset + 1u].quoted || !parse_i32_token(tokens[offset + 1u], values[offset], int_error))
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "field 'step' requires four integers");
      out.steps.push_back(ct::content::PresentationAudioStep{values[0], values[1], values[2], values[3]});
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation audio keyword '" + keyword + "'");
    }
    ++index;
  }
  core::Status status = require_present(ctx, header_line, has_label, "label");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_kind, "kind");
  if (!status)
    return status;
  return require_present(ctx, header_line, has_representation, "representation");
}

core::Status parse_presentation_cue_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                            ct::content::PresentationCueDefinition& out)
{
  bool has_label = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation cue block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation cue field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "entry")
    {
      if (tokens.size() != 7)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'entry' requires tick action audio gain duration loop");
      for (const Token& token : tokens)
        if (token.quoted)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "cue entry tokens must be unquoted");
      if (out.entries.size() >= ctx.limits->content_limits.max_presentation_cue_entries)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation cue exceeds configured entry limit");
      ct::content::PresentationCueEntry entry;
      std::string int_error;
      if (!parse_i32_token(tokens[1], entry.tick, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      const std::optional<ct::content::PresentationCueAction> action =
        ct::content::presentation_cue_action_from_token(tokens[2].text);
      if (!action.has_value())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown presentation cue action");
      entry.action = *action;
      if (tokens[3].text != "none")
      {
        core::Status status =
          reference_from_id(ct::content::kPresentationAudioFamily, tokens[3].text, entry.audio.emplace(),
                            std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
      }
      if (!parse_i32_token(tokens[4], entry.gain, int_error) ||
          !parse_i32_token(tokens[5], entry.duration_ticks, int_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           int_error);
      std::string bool_error;
      if (!parse_bool_token(tokens[6], entry.loop, bool_error))
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           bool_error);
      out.entries.push_back(std::move(entry));
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation cue keyword '" + keyword + "'");
    }
    ++index;
  }
  return require_present(ctx, header_line, has_label, "label");
}

core::Status parse_presentation_show_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                             ct::content::PresentationShowDefinition& out)
{
  bool has_label = false;
  bool has_scene = false;
  bool has_ui = false;
  bool has_cue = false;
  bool has_default_locale = false;
  bool has_fallback_locale = false;
  bool has_font_placeholder = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "presentation show block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a presentation show field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (has_label)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source,
                             line.number, "duplicate field 'label'");
        out.label = tokens[1].text;
        has_label = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "scene" || keyword == "ui" || keyword == "cue" || keyword == "font")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one content identity");
      bool& present = keyword == "scene" ? has_scene
                      : keyword == "ui"  ? has_ui
                      : keyword == "cue" ? has_cue
                                         : has_font_placeholder;
      if (keyword != "font" && present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      const std::string_view family = keyword == "scene" ? ct::content::kPresentationSceneFamily
                                      : keyword == "ui"  ? ct::content::kPresentationUiFamily
                                      : keyword == "cue" ? ct::content::kPresentationCueFamily
                                                         : ct::content::kPresentationFontFamily;
      ct::content::ContentReference reference;
      core::Status status =
        reference_from_id(family, tokens[1].text, reference, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      if (keyword == "scene")
      {
        out.scene = reference;
        has_scene = true;
      }
      else if (keyword == "ui")
      {
        out.ui = reference;
        has_ui = true;
      }
      else if (keyword == "cue")
      {
        out.cue = reference;
        has_cue = true;
      }
      else
      {
        out.font = reference;
      }
    }
    else if (keyword == "text")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field 'text' requires one text content identity");
      if (out.texts.size() >= ctx.limits->content_limits.max_presentation_show_texts)
        return parse_error(core::ErrorCategory::resource_exhausted, "content_io.limit_exceeded", ctx.source,
                           line.number, "presentation show exceeds configured text reference limit");
      ct::content::ContentReference reference;
      core::Status status = reference_from_id(ct::content::kPresentationTextFamily, tokens[1].text, reference,
                                              std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.texts.push_back(reference);
    }
    else if (keyword == "default_locale" || keyword == "fallback_locale")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "field '" + keyword + "' requires one locale token");
      bool& present = keyword == "default_locale" ? has_default_locale : has_fallback_locale;
      if (present)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.duplicate_field", ctx.source, line.number,
                           "duplicate field '" + keyword + "'");
      (keyword == "default_locale" ? out.default_locale : out.fallback_locale) = tokens[1].text;
      present = true;
    }
    else
    {
      if (core::Status status = parse_only_requirement_field(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source,
                           line.number, "unknown presentation show keyword '" + keyword + "'");
    }
    ++index;
  }
  core::Status status = require_present(ctx, header_line, has_label, "label");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_scene, "scene");
  if (!status)
    return status;
  status = require_present(ctx, header_line, has_ui, "ui");
  if (!status)
    return status;
  return require_present(ctx, header_line, has_cue, "cue");
}
