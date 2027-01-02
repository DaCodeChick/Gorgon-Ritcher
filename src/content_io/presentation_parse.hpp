// Private authored-content parsing helpers for logical presentation families.
// Included inside the anonymous namespace of authored_content.cpp after the shared parser helpers.

Core::Status ParsePresentationRequirementLine(const ParserContext& ctx, const Line& line,
                                              const std::vector<Token>& tokens,
                                              std::vector<CT::Content::PresentationCapabilityRequirement>& out)
{
  if (tokens.size() != 3 && tokens.size() != 5)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "field 'requirement' requires capability, version and optional fallback capability/version");
  for (const Token& token : tokens)
    if (token.quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                        "requirement tokens must be unquoted");
  CT::Content::PresentationCapabilityRequirement requirement;
  requirement.capability = tokens[1].text;
  Core::Status status = ParsePositiveU32Field(ctx, line, tokens[2], requirement.minVersion);
  if (!status)
    return status;
  if (tokens.size() == 5)
  {
    requirement.fallbackCapability = tokens[3].text;
    status = ParsePositiveU32Field(ctx, line, tokens[4], requirement.fallbackVersion);
    if (!status)
      return status;
  }
  out.push_back(std::move(requirement));
  return Core::Status::Ok();
}

Core::Status ParseOnlyRequirementField(const ParserContext& ctx, const Line& line, const std::vector<Token>& tokens,
                                       std::vector<CT::Content::PresentationCapabilityRequirement>& out, bool& handled)
{
  handled = tokens[0].text == "requirement";
  if (!handled)
    return Core::Status::Ok();
  return ParsePresentationRequirementLine(ctx, line, tokens, out);
}

Core::Status ParsePresentationVisualPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                            CT::Content::PresentationVisualDefinition& out)
{
  bool hasLabel = false;
  bool hasKind = false;
  bool hasWidth = false;
  bool hasHeight = false;
  bool hasColorMode = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation visual block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation visual field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "kind")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'kind' requires a visual kind token");
      const std::optional<CT::Content::PresentationVisualKind> kind =
        CT::Content::PresentationVisualKindFromToken(tokens[1].text);
      if (!kind.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation visual kind");
      if (hasKind)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'kind'");
      out.kind = *kind;
      hasKind = true;
    }
    else if (keyword == "width" || keyword == "height")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "width" ? hasWidth : hasHeight;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      std::string intError;
      std::int32_t& target = keyword == "width" ? out.width : out.height;
      if (!ParseI32Token(tokens[1], target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      present = true;
    }
    else if (keyword == "color_mode")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'color_mode' requires indexed or true_color");
      const std::optional<CT::Content::PresentationColorMode> mode =
        CT::Content::PresentationColorModeFromToken(tokens[1].text);
      if (!mode.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation color mode");
      if (hasColorMode)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'color_mode'");
      out.colorMode = *mode;
      hasColorMode = true;
    }
    else if (keyword == "palette")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'palette' requires one rrggbb token");
      if (out.palette.size() >= ctx.limits->contentLimits.maxPresentationPalette)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation palette exceeds configured limit");
      out.palette.push_back(tokens[1].text);
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation visual keyword '" + keyword + "'");
    }
    ++index;
  }
  Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasKind, "kind");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasWidth, "width");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasHeight, "height");
  if (!status)
    return status;
  return RequirePresent(ctx, headerLine, hasColorMode, "color_mode");
}

Core::Status ParsePresentationAnimationPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                               CT::Content::PresentationAnimationDefinition& out)
{
  bool hasLabel = false;
  bool hasLoop = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation animation block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation animation field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "loop")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'loop' requires true or false");
      if (hasLoop)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'loop'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], out.loop, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      hasLoop = true;
    }
    else if (keyword == "frame")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'frame' requires visual identity and hold ticks");
      if (out.frames.size() >= ctx.limits->contentLimits.maxPresentationAnimationFrames)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation animation exceeds configured frame limit");
      CT::Content::PresentationAnimationFrame frame;
      Core::Status status = ReferenceFromID(CT::Content::PresentationVisualFamily, tokens[1].text, frame.visual,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      std::string intError;
      if (!ParseI32Token(tokens[2], frame.holdTicks, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      out.frames.push_back(frame);
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation animation keyword '" + keyword + "'");
    }
    ++index;
  }
  return RequirePresent(ctx, headerLine, hasLabel, "label");
}

Core::Status ParsePresentationLayerPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                           CT::Content::PresentationLayerDefinition& out)
{
  bool hasVisual = false;
  bool hasAnimation = false;
  bool hasPosition = false;
  bool hasOrder = false;
  bool hasOpacity = false;
  bool hasParallax = false;
  bool hasVisible = false;
  bool hasBlend = false;
  bool hasEffect = false;
  bool hasClip = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "layer block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a layer field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "visual" || keyword == "animation")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one content identity");
      bool& present = keyword == "visual" ? hasVisual : hasAnimation;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate layer field '" + keyword + "'");
      const std::string_view family =
        keyword == "visual" ? CT::Content::PresentationVisualFamily : CT::Content::PresentationAnimationFamily;
      CT::Content::ContentReference reference;
      Core::Status status =
        ReferenceFromID(family, tokens[1].text, reference, std::string(ctx.source), line.number, *ctx.limits);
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
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires " + std::to_string(expected - 1u) + " integers");
      std::int32_t values[4]{0, 0, 0, 0};
      std::string intError;
      for (std::size_t offset = 1; offset < expected; ++offset)
        if (tokens[offset].quoted || !ParseI32Token(tokens[offset], values[offset - 1u], intError))
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            intError.empty() ? "expected integer coordinate" : intError);
      if (keyword == "position")
      {
        if (hasPosition)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate layer field 'position'");
        out.x = values[0];
        out.y = values[1];
        hasPosition = true;
      }
      else
      {
        if (hasClip)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate layer field 'clip'");
        out.hasClip = true;
        out.clipX = values[0];
        out.clipY = values[1];
        out.clipWidth = values[2];
        out.clipHeight = values[3];
        hasClip = true;
      }
    }
    else if (keyword == "order" || keyword == "opacity" || keyword == "parallax")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "order" ? hasOrder : keyword == "opacity" ? hasOpacity : hasParallax;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate layer field '" + keyword + "'");
      std::int32_t& target = keyword == "order" ? out.order : keyword == "opacity" ? out.opacity : out.parallax;
      std::string intError;
      if (!ParseI32Token(tokens[1], target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      present = true;
    }
    else if (keyword == "visible")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'visible' requires true or false");
      if (hasVisible)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate layer field 'visible'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], out.visible, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      hasVisible = true;
    }
    else if (keyword == "blend")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'blend' requires alpha, add or multiply");
      const std::optional<CT::Content::PresentationBlendMode> mode =
        CT::Content::PresentationBlendModeFromToken(tokens[1].text);
      if (!mode.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation blend mode");
      if (hasBlend)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate layer field 'blend'");
      out.blend = *mode;
      hasBlend = true;
    }
    else if (keyword == "effect")
    {
      if (tokens.size() != 2 && tokens.size() != 4)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'effect' requires kind and optional two parameters");
      if (hasEffect)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate layer field 'effect'");
      const std::optional<CT::Content::PresentationEffectKind> kind =
        CT::Content::PresentationEffectKindFromToken(tokens[1].text);
      if (!kind.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation effect kind");
      out.effect = *kind;
      if (tokens.size() == 4)
      {
        std::string intError;
        if (tokens[2].quoted || tokens[3].quoted || !ParseI32Token(tokens[2], out.effectParam1, intError) ||
            !ParseI32Token(tokens[3], out.effectParam2, intError))
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "field 'effect' parameters must be integers");
      }
      hasEffect = true;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown layer field '" + keyword + "'");
    }
    ++index;
  }
  if (hasVisual == hasAnimation)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "layer requires exactly one of 'visual' or 'animation'");
  return Core::Status::Ok();
}

Core::Status ParsePresentationScenePayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                           CT::Content::PresentationSceneDefinition& out)
{
  bool hasLabel = false;
  bool hasCamera = false;
  bool hasTransition = false;
  bool hasBackdrop = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation scene block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation scene field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "backdrop")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'backdrop' requires one rrggbb color token");
      if (hasBackdrop)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'backdrop'");
      out.backdropColor = tokens[1].text;
      hasBackdrop = true;
    }
    else if (keyword == "camera")
    {
      if (tokens.size() != 8)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'camera' requires x y zoom viewport_x viewport_y width height");
      if (hasCamera)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'camera'");
      std::int32_t values[7]{0, 0, 0, 0, 0, 0, 0};
      std::string intError;
      for (std::size_t offset = 0; offset < 7u; ++offset)
        if (tokens[offset + 1u].quoted || !ParseI32Token(tokens[offset + 1u], values[offset], intError))
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "field 'camera' requires seven integers");
      out.camera.x = values[0];
      out.camera.y = values[1];
      out.camera.zoom = values[2];
      out.camera.viewportX = values[3];
      out.camera.viewportY = values[4];
      out.camera.viewportWidth = values[5];
      out.camera.viewportHeight = values[6];
      hasCamera = true;
    }
    else if (keyword == "transition")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'transition' requires kind and non-negative ticks");
      if (hasTransition)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'transition'");
      const std::optional<CT::Content::PresentationTransitionKind> kind =
        CT::Content::PresentationTransitionKindFromToken(tokens[1].text);
      if (!kind.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation transition kind");
      out.transition.kind = *kind;
      std::string intError;
      if (!ParseI32Token(tokens[2], out.transition.ticks, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      hasTransition = true;
    }
    else if (keyword == "layer")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "block 'layer' requires one local name");
      if (out.layers.size() >= ctx.limits->contentLimits.maxPresentationSceneLayers)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation scene exceeds configured layer limit");
      CT::Content::PresentationLayerDefinition layer;
      layer.name = tokens[1].text;
      const std::size_t blockLine = line.number;
      ++index;
      Core::Status status = ParsePresentationLayerPayload(ctx, index, blockLine, layer);
      if (!status)
        return status;
      out.layers.push_back(std::move(layer));
      continue;
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation scene keyword '" + keyword + "'");
    }
    ++index;
  }
  return RequirePresent(ctx, headerLine, hasLabel, "label");
}

Core::Status ParsePresentationFontPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                          CT::Content::PresentationFontDefinition& out)
{
  bool hasLabel = false;
  bool hasFamily = false;
  bool hasStyle = false;
  bool hasProportional = false;
  bool hasAscent = false;
  bool hasDescent = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation font block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation font field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "family" || keyword == "style")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one token");
      bool& present = keyword == "family" ? hasFamily : hasStyle;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      (keyword == "family" ? out.family : out.style) = tokens[1].text;
      present = true;
    }
    else if (keyword == "proportional")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'proportional' requires true or false");
      if (hasProportional)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'proportional'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], out.proportional, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      hasProportional = true;
    }
    else if (keyword == "ascent" || keyword == "descent")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "ascent" ? hasAscent : hasDescent;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      std::int32_t& target = keyword == "ascent" ? out.ascent : out.descent;
      std::string intError;
      if (!ParseI32Token(tokens[1], target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      present = true;
    }
    else if (keyword == "glyph")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'glyph' requires first and last code point integers");
      if (out.glyphRanges.size() >= ctx.limits->contentLimits.maxPresentationGlyphRanges)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation font exceeds configured glyph range limit");
      std::int64_t first = 0;
      std::int64_t last = 0;
      std::string intError;
      if (!ParseI64(tokens[1], first, intError) || !ParseI64(tokens[2], last, intError) || first < 0 || last < 0 ||
          first > 0x10FFFF || last > 0x10FFFF)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'glyph' requires valid Unicode code point bounds");
      out.glyphRanges.push_back(
        CT::Content::PresentationGlyphRange{static_cast<std::uint32_t>(first), static_cast<std::uint32_t>(last)});
    }
    else if (keyword == "fallback")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'fallback' requires 'none' or a font content identity");
      CT::Content::ContentReference reference;
      Core::Status status = ReferenceFromID(CT::Content::PresentationFontFamily, tokens[1].text, reference,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.fallback = reference;
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation font keyword '" + keyword + "'");
    }
    ++index;
  }
  Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasFamily, "family");
  if (!status)
    return status;
  return RequirePresent(ctx, headerLine, hasStyle, "style");
}

Core::Status ParsePresentationTextPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                          CT::Content::PresentationTextDefinition& out)
{
  bool hasLabel = false;
  bool hasKey = false;
  bool hasFamily = false;
  bool hasDefaultLocale = false;
  bool hasDefaultText = false;
  bool hasAlignment = false;
  bool hasMaxWidth = false;
  bool hasMaxLines = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation text block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation text field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "key")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'key' requires one lowercase message key token");
      if (hasKey)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'key'");
      out.key = tokens[1].text;
      hasKey = true;
    }
    else if (keyword == "family")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'family' requires menu, dialogue or help");
      const std::optional<CT::Content::TextExecutionFamily> family =
        CT::Content::TextExecutionFamilyFromToken(tokens[1].text);
      if (!family.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation text execution family");
      if (hasFamily)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'family'");
      out.executionFamily = *family;
      hasFamily = true;
    }
    else if (keyword == "default_locale" || keyword == "fallback_locale" || keyword == "default_text" ||
             keyword == "alignment")
    {
      const bool isText = keyword == "default_text";
      if (tokens.size() != 2 || tokens[1].quoted != isText)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' has an invalid value form");
      if (keyword == "default_locale")
      {
        if (hasDefaultLocale)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'default_locale'");
        out.defaultLocale = tokens[1].text;
        hasDefaultLocale = true;
      }
      else if (keyword == "fallback_locale")
      {
        out.fallbackLocale = tokens[1].text == "none" ? std::string{} : tokens[1].text;
      }
      else if (keyword == "default_text")
      {
        if (hasDefaultText)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'default_text'");
        out.defaultText = tokens[1].text;
        hasDefaultText = true;
      }
      else
      {
        if (hasAlignment)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'alignment'");
        out.alignment = tokens[1].text;
        hasAlignment = true;
      }
    }
    else if (keyword == "entry")
    {
      if (tokens.size() != 3 || tokens[1].quoted || !tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'entry' requires locale token and quoted text");
      if (out.entries.size() >= ctx.limits->contentLimits.maxPresentationTextEntries)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation text exceeds configured localized entry limit");
      out.entries.push_back(CT::Content::PresentationTextEntry{tokens[1].text, tokens[2].text});
    }
    else if (keyword == "font")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'font' requires one font content identity");
      if (tokens[1].text == "none")
      {
        out.font.reset();
      }
      else
      {
        CT::Content::ContentReference reference;
        Core::Status status = ReferenceFromID(CT::Content::PresentationFontFamily, tokens[1].text, reference,
                                              std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        out.font = reference;
      }
    }
    else if (keyword == "max_width" || keyword == "max_lines")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "max_width" ? hasMaxWidth : hasMaxLines;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      std::int32_t& target = keyword == "max_width" ? out.maxWidth : out.maxLines;
      std::string intError;
      if (!ParseI32Token(tokens[1], target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      present = true;
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation text keyword '" + keyword + "'");
    }
    ++index;
  }
  Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasKey, "key");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasFamily, "family");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasDefaultLocale, "default_locale");
  if (!status)
    return status;
  return RequirePresent(ctx, headerLine, hasDefaultText, "default_text");
}

Core::Status ParsePresentationUIElementPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                               CT::Content::PresentationUIElementDefinition& out)
{
  bool hasKind = false;
  bool hasRect = false;
  bool hasOrder = false;
  bool hasVisible = false;
  bool hasFocusable = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "element block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an element field keyword");
    const std::string& keyword = tokens[0].text;
    if (keyword == "kind" || keyword == "action")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one token");
      if (keyword == "kind")
      {
        if (hasKind)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate element field 'kind'");
        out.kind = tokens[1].text;
        hasKind = true;
      }
      else
      {
        out.action = tokens[1].text == "none" ? std::string{} : tokens[1].text;
      }
    }
    else if (keyword == "rect")
    {
      if (tokens.size() != 5)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'rect' requires x y width height");
      if (hasRect)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate element field 'rect'");
      std::int32_t values[4]{0, 0, 0, 0};
      std::string intError;
      for (std::size_t offset = 0; offset < 4u; ++offset)
        if (tokens[offset + 1u].quoted || !ParseI32Token(tokens[offset + 1u], values[offset], intError))
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "field 'rect' requires four integers");
      out.x = values[0];
      out.y = values[1];
      out.width = values[2];
      out.height = values[3];
      hasRect = true;
    }
    else if (keyword == "order")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'order' requires one integer value");
      if (hasOrder)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate element field 'order'");
      std::string intError;
      if (!ParseI32Token(tokens[1], out.order, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      hasOrder = true;
    }
    else if (keyword == "visible" || keyword == "focusable")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires true or false");
      bool& present = keyword == "visible" ? hasVisible : hasFocusable;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate element field '" + keyword + "'");
      std::string boolError;
      bool& target = keyword == "visible" ? out.visible : out.focusable;
      if (!ParseBoolToken(tokens[1], target, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      present = true;
    }
    else if (keyword == "text" || keyword == "visual")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires 'none' or a content identity");
      std::optional<CT::Content::ContentReference>& target = keyword == "text" ? out.text : out.visual;
      if (tokens[1].text == "none")
      {
        target.reset();
      }
      else
      {
        const std::string_view family =
          keyword == "text" ? CT::Content::PresentationTextFamily : CT::Content::PresentationVisualFamily;
        CT::Content::ContentReference reference;
        Core::Status status =
          ReferenceFromID(family, tokens[1].text, reference, std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
        target = reference;
      }
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown element field '" + keyword + "'");
    }
    ++index;
  }
  return RequirePresent(ctx, headerLine, hasRect, "rect");
}

Core::Status ParsePresentationUIPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                        CT::Content::PresentationUIDefinition& out)
{
  bool hasLabel = false;
  bool hasInitialFocus = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation UI block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation UI field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "initial_focus")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'initial_focus' requires 'none' or an element name");
      if (hasInitialFocus)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'initial_focus'");
      out.initialFocus = tokens[1].text == "none" ? std::string{} : tokens[1].text;
      hasInitialFocus = true;
    }
    else if (keyword == "element")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "block 'element' requires one local name");
      if (out.elements.size() >= ctx.limits->contentLimits.maxPresentationUIElements)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation UI exceeds configured element limit");
      CT::Content::PresentationUIElementDefinition element;
      element.name = tokens[1].text;
      const std::size_t blockLine = line.number;
      ++index;
      Core::Status status = ParsePresentationUIElementPayload(ctx, index, blockLine, element);
      if (!status)
        return status;
      out.elements.push_back(std::move(element));
      continue;
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation UI keyword '" + keyword + "'");
    }
    ++index;
  }
  return RequirePresent(ctx, headerLine, hasLabel, "label");
}

Core::Status ParsePresentationAudioPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                           CT::Content::PresentationAudioDefinition& out)
{
  bool hasLabel = false;
  bool hasKind = false;
  bool hasRepresentation = false;
  bool hasTempo = false;
  bool hasLoop = false;
  bool hasLoopStart = false;
  bool hasLoopEnd = false;
  bool hasSampleFrames = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation audio block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation audio field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "kind" || keyword == "representation")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one token");
      if (keyword == "kind")
      {
        const std::optional<CT::Content::PresentationAudioKind> kind =
          CT::Content::PresentationAudioKindFromToken(tokens[1].text);
        if (!kind.has_value())
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "unknown presentation audio kind");
        if (hasKind)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'kind'");
        out.kind = *kind;
        hasKind = true;
      }
      else
      {
        const std::optional<CT::Content::PresentationAudioRepresentation> representation =
          CT::Content::PresentationAudioRepresentationFromToken(tokens[1].text);
        if (!representation.has_value())
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "unknown presentation audio representation");
        if (hasRepresentation)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'representation'");
        out.representation = *representation;
        hasRepresentation = true;
      }
    }
    else if (keyword == "loop")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'loop' requires true or false");
      if (hasLoop)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field 'loop'");
      std::string boolError;
      if (!ParseBoolToken(tokens[1], out.loop, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      hasLoop = true;
    }
    else if (keyword == "tempo" || keyword == "loop_start" || keyword == "loop_end" || keyword == "sample_frames")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one integer value");
      bool& present = keyword == "tempo"        ? hasTempo
                      : keyword == "loop_start" ? hasLoopStart
                      : keyword == "loop_end"   ? hasLoopEnd
                                                : hasSampleFrames;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      std::int32_t& target = keyword == "tempo"        ? out.tempo
                             : keyword == "loop_start" ? out.loopStart
                             : keyword == "loop_end"   ? out.loopEnd
                                                       : out.sampleFrames;
      std::string intError;
      if (!ParseI32Token(tokens[1], target, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      present = true;
    }
    else if (keyword == "step")
    {
      if (tokens.size() != 5)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'step' requires tick tone duration gain");
      if (out.steps.size() >= ctx.limits->contentLimits.maxPresentationAudioSteps)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation audio exceeds configured step limit");
      std::int32_t values[4]{0, 0, 0, 0};
      std::string intError;
      for (std::size_t offset = 0; offset < 4u; ++offset)
        if (tokens[offset + 1u].quoted || !ParseI32Token(tokens[offset + 1u], values[offset], intError))
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "field 'step' requires four integers");
      out.steps.push_back(CT::Content::PresentationAudioStep{values[0], values[1], values[2], values[3]});
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation audio keyword '" + keyword + "'");
    }
    ++index;
  }
  Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasKind, "kind");
  if (!status)
    return status;
  return RequirePresent(ctx, headerLine, hasRepresentation, "representation");
}

Core::Status ParsePresentationCuePayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                         CT::Content::PresentationCueDefinition& out)
{
  bool hasLabel = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation cue block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation cue field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "entry")
    {
      if (tokens.size() != 7)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'entry' requires tick action audio gain duration loop");
      for (const Token& token : tokens)
        if (token.quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "cue entry tokens must be unquoted");
      if (out.entries.size() >= ctx.limits->contentLimits.maxPresentationCueEntries)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation cue exceeds configured entry limit");
      CT::Content::PresentationCueEntry entry;
      std::string intError;
      if (!ParseI32Token(tokens[1], entry.tick, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      const std::optional<CT::Content::PresentationCueAction> action =
        CT::Content::PresentationCueActionFromToken(tokens[2].text);
      if (!action.has_value())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown presentation cue action");
      entry.action = *action;
      if (tokens[3].text != "none")
      {
        Core::Status status = ReferenceFromID(CT::Content::PresentationAudioFamily, tokens[3].text,
                                              entry.audio.emplace(), std::string(ctx.source), line.number, *ctx.limits);
        if (!status)
          return status;
      }
      if (!ParseI32Token(tokens[4], entry.gain, intError) || !ParseI32Token(tokens[5], entry.durationTicks, intError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          intError);
      std::string boolError;
      if (!ParseBoolToken(tokens[6], entry.loop, boolError))
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          boolError);
      out.entries.push_back(std::move(entry));
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation cue keyword '" + keyword + "'");
    }
    ++index;
  }
  return RequirePresent(ctx, headerLine, hasLabel, "label");
}

Core::Status ParsePresentationShowPayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                          CT::Content::PresentationShowDefinition& out)
{
  bool hasLabel = false;
  bool hasScene = false;
  bool hasUI = false;
  bool hasCue = false;
  bool hasDefaultLocale = false;
  bool hasFallbackLocale = false;
  bool hasFontPlaceholder = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "presentation show block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
    {
      ++index;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a presentation show field keyword");
    const std::string& keyword = tokens[0].text;
    bool handled = false;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one quoted text value");
      if (keyword == "label")
      {
        if (hasLabel)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                            "duplicate field 'label'");
        out.label = tokens[1].text;
        hasLabel = true;
      }
      else
      {
        out.description = tokens[1].text;
      }
    }
    else if (keyword == "scene" || keyword == "ui" || keyword == "cue" || keyword == "font")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one content identity");
      bool& present = keyword == "scene" ? hasScene
                      : keyword == "ui"  ? hasUI
                      : keyword == "cue" ? hasCue
                                         : hasFontPlaceholder;
      if (keyword != "font" && present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      const std::string_view family = keyword == "scene" ? CT::Content::PresentationSceneFamily
                                      : keyword == "ui"  ? CT::Content::PresentationUIFamily
                                      : keyword == "cue" ? CT::Content::PresentationCueFamily
                                                         : CT::Content::PresentationFontFamily;
      CT::Content::ContentReference reference;
      Core::Status status =
        ReferenceFromID(family, tokens[1].text, reference, std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      if (keyword == "scene")
      {
        out.scene = reference;
        hasScene = true;
      }
      else if (keyword == "ui")
      {
        out.ui = reference;
        hasUI = true;
      }
      else if (keyword == "cue")
      {
        out.cue = reference;
        hasCue = true;
      }
      else
      {
        out.font = reference;
      }
    }
    else if (keyword == "text")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field 'text' requires one text content identity");
      if (out.texts.size() >= ctx.limits->contentLimits.maxPresentationShowTexts)
        return ParseError(Core::ErrorCategory::ResourceExhausted, "content_io.limit_exceeded", ctx.source, line.number,
                          "presentation show exceeds configured text reference limit");
      CT::Content::ContentReference reference;
      Core::Status status = ReferenceFromID(CT::Content::PresentationTextFamily, tokens[1].text, reference,
                                            std::string(ctx.source), line.number, *ctx.limits);
      if (!status)
        return status;
      out.texts.push_back(reference);
    }
    else if (keyword == "default_locale" || keyword == "fallback_locale")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "field '" + keyword + "' requires one locale token");
      bool& present = keyword == "default_locale" ? hasDefaultLocale : hasFallbackLocale;
      if (present)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.duplicate_field", ctx.source, line.number,
                          "duplicate field '" + keyword + "'");
      (keyword == "default_locale" ? out.defaultLocale : out.fallbackLocale) = tokens[1].text;
      present = true;
    }
    else
    {
      if (Core::Status status = ParseOnlyRequirementField(ctx, line, tokens, out.requirements, handled); !status)
        return status;
      if (!handled)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                          "unknown presentation show keyword '" + keyword + "'");
    }
    ++index;
  }
  Core::Status status = RequirePresent(ctx, headerLine, hasLabel, "label");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasScene, "scene");
  if (!status)
    return status;
  status = RequirePresent(ctx, headerLine, hasUI, "ui");
  if (!status)
    return status;
  return RequirePresent(ctx, headerLine, hasCue, "cue");
}
