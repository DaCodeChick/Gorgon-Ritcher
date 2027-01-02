// Shared private typed-field parsing helpers for authored content families.
// Included inside the anonymous namespace of authored_content.cpp after shared token helpers.

Core::Status ParseI64Field(const ParserContext& ctx, const Line& line, const Token& token, std::int64_t& out)
{
  std::string error;
  if (!ParseI64(token, out, error))
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number, error);
  return Core::Status::Ok();
}

Core::Status ParseBoolField(const ParserContext& ctx, const Line& line, const Token& token, bool& out)
{
  std::string error;
  if (!ParseBoolToken(token, out, error))
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number, error);
  return Core::Status::Ok();
}

Core::Status ParsePositiveU32Field(const ParserContext& ctx, const Line& line, const Token& token, std::uint32_t& out)
{
  std::int64_t value = 0;
  if (Core::Status status = ParseI64Field(ctx, line, token, value); !status)
    return status;
  if (value < 1 || value > std::numeric_limits<std::uint32_t>::max())
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "expected a positive 32-bit integer");
  out = static_cast<std::uint32_t>(value);
  return Core::Status::Ok();
}
