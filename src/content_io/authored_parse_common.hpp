// Shared private typed-field parsing helpers for authored content families.
// Included inside the anonymous namespace of authored_content.cpp after shared token helpers.

core::Status parse_i64_field(const ParserContext& ctx, const Line& line, const Token& token, std::int64_t& out)
{
  std::string error;
  if (!parse_i64(token, out, error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       error);
  return core::Status::ok();
}

core::Status parse_bool_field(const ParserContext& ctx, const Line& line, const Token& token, bool& out)
{
  std::string error;
  if (!parse_bool_token(token, out, error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       error);
  return core::Status::ok();
}

core::Status parse_positive_u32_field(const ParserContext& ctx, const Line& line, const Token& token,
                                      std::uint32_t& out)
{
  std::int64_t value = 0;
  if (core::Status status = parse_i64_field(ctx, line, token, value); !status)
    return status;
  if (value < 1 || value > std::numeric_limits<std::uint32_t>::max())
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       "expected a positive 32-bit integer");
  out = static_cast<std::uint32_t>(value);
  return core::Status::ok();
}
