// Private authored-content parsing helpers for optional package persistence metadata.
// Included inside the anonymous namespace of authored_content.cpp after shared helpers.

Core::Status ParsePersistenceNamespace(const ParserContext& ctx, const Line& line, const Token& token,
                                       CT::Content::ContentNamespace& out)
{
  if (token.quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "namespace must be an unquoted token");
  Core::Status status = CT::Content::ParseContentNamespace(token.text, out, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, line.number);
  return Core::Status::Ok();
}

Core::Status ParsePersistenceID(const ParserContext& ctx, const Line& line, const Token& token,
                                CT::Content::ContentID& out)
{
  if (token.quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "content identity must be an unquoted token");
  Core::Status status = CT::Content::ContentID::Parse(token.text, out, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, line.number);
  return Core::Status::Ok();
}

Core::Status ParsePersistenceFieldName(const ParserContext& ctx, const Line& line, const Token& token,
                                       std::string& out)
{
  if (token.quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "persistence field name must be unquoted");
  out = token.text;
  return Core::Status::Ok();
}

Core::Status ParsePersistenceBlockEnd(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                      std::vector<Token>& tokens, const Line*& lineOut)
{
  if (index >= ctx.lines->size())
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "persistence block is missing terminating 'end'");
  lineOut = &(*ctx.lines)[index];
  std::string tokenError;
  if (!TokenizeLine(lineOut->text, tokens, tokenError))
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, lineOut->number,
                      tokenError);
  ++index;
  return Core::Status::Ok();
}

bool IsPersistenceBlockEnd(const std::vector<Token>& tokens) noexcept
{
  return tokens.size() == 1u && !tokens[0].quoted && tokens[0].text == "end";
}

Core::Status ParsePersistenceSchemaBlock(const ParserContext& ctx, std::size_t& index, const Line& headerObject,
                                         const std::vector<Token>& header, CT::Content::ContentPackage& package)
{
  const std::size_t headerLine = headerObject.number;
  if (header.size() != 3u || header[1].quoted || header[2].quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, headerLine,
                      "expected 'persistence_schema <namespace> <version>'");
  CT::Content::PersistenceSchemaDefinition schema;
  if (Core::Status status = ParsePersistenceNamespace(ctx, headerObject, header[1], schema.nameSpace); !status)
    return status;
  if (Core::Status status = ParsePositiveU32Field(ctx, headerObject, header[2], schema.version); !status)
    return status;
  std::size_t cursor = index;
  while (true)
  {
    std::vector<Token> tokens;
    const Line* line = nullptr;
    if (Core::Status status = ParsePersistenceBlockEnd(ctx, cursor, headerLine, tokens, line); !status)
      return status;
    if (IsPersistenceBlockEnd(tokens))
    {
      index = cursor;
      break;
    }
    if (tokens.empty() || tokens[0].quoted || tokens[0].text != "field" || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line->number,
                        "expected 'field <type> <name> ...' or 'end' in persistence schema");
    if (tokens.size() < 3u || tokens[1].quoted || tokens[2].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                        "persistence schema field requires a type and name");
    CT::Content::PersistenceFieldDefinition field;
    if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], field.name); !status)
      return status;
    if (Core::Status status = CT::Content::ParsePersistenceFieldType(tokens[1].text, field.type); !status)
      return Contextualize(std::move(status), ctx.source, line->number);
    switch (field.type)
    {
    case CT::Content::PersistenceFieldType::Integer:
      if (tokens.size() != 5u || tokens[3].quoted || tokens[4].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "integer field requires '<name> <minimum> <maximum>'");
      if (Core::Status status = ParseI64Field(ctx, *line, tokens[3], field.minimum); !status)
        return status;
      if (Core::Status status = ParseI64Field(ctx, *line, tokens[4], field.maximum); !status)
        return status;
      break;
    case CT::Content::PersistenceFieldType::Boolean:
      if (tokens.size() != 3u)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "boolean field requires only '<name>'");
      break;
    case CT::Content::PersistenceFieldType::Text: {
      if (tokens.size() != 4u || tokens[3].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "text field requires '<name> <maximum-bytes>'");
      std::uint32_t maxBytes = 0;
      if (Core::Status status = ParsePositiveU32Field(ctx, *line, tokens[3], maxBytes); !status)
        return status;
      field.maxBytes = maxBytes;
      break;
    }
    case CT::Content::PersistenceFieldType::Reference: {
      if (tokens.size() != 4u || tokens[3].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "reference field requires '<name> <expected-family>'");
      if (Core::Status status =
            CT::Content::ParseContentFamily(tokens[3].text, field.referenceFamily, ctx.limits->contentLimits);
          !status)
        return Contextualize(std::move(status), ctx.source, line->number);
      break;
    }
    }
    schema.fields.push_back(std::move(field));
  }
  package.persistenceSchemas.push_back(std::move(schema));
  return Core::Status::Ok();
}

Core::Status ParsePersistenceMigrationBlock(const ParserContext& ctx, std::size_t& index, const Line& headerObject,
                                            const std::vector<Token>& header, CT::Content::ContentPackage& package)
{
  const std::size_t headerLine = headerObject.number;
  if (header.size() != 5u || header[1].quoted || header[2].quoted || header[3].quoted || header[4].quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, headerLine,
                      "expected 'persistence_migration <source-namespace> <source-version> <target-namespace> "
                      "<target-version>'");
  const Line& headerLineObject = headerObject;
  CT::Content::PersistenceMigrationDefinition migration;
  if (Core::Status status = ParsePersistenceNamespace(ctx, headerLineObject, header[1], migration.sourceNamespace);
      !status)
    return status;
  if (Core::Status status = ParsePositiveU32Field(ctx, headerLineObject, header[2], migration.sourceVersion);
      !status)
    return status;
  if (Core::Status status = ParsePersistenceNamespace(ctx, headerLineObject, header[3], migration.targetNamespace);
      !status)
    return status;
  if (Core::Status status = ParsePositiveU32Field(ctx, headerLineObject, header[4], migration.targetVersion);
      !status)
    return status;
  std::size_t cursor = index;
  while (true)
  {
    std::vector<Token> tokens;
    const Line* line = nullptr;
    if (Core::Status status = ParsePersistenceBlockEnd(ctx, cursor, headerLine, tokens, line); !status)
      return status;
    if (IsPersistenceBlockEnd(tokens))
    {
      index = cursor;
      break;
    }
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line->number,
                        "expected migration operation or 'end'");
    CT::Content::PersistenceMigrationOperation operation;
    const std::string& keyword = tokens[0].text;
    if (keyword == "rename")
    {
      if (tokens.size() != 3u || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "rename requires '<old-field> <new-field>'");
      operation.kind = CT::Content::PersistenceMigrationOperationKind::RenameField;
      if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[1], operation.field); !status)
        return status;
      if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.targetField); !status)
        return status;
    }
    else if (keyword == "remove")
    {
      if (tokens.size() != 2u || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "remove requires '<field>'");
      operation.kind = CT::Content::PersistenceMigrationOperationKind::RemoveField;
      if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[1], operation.field); !status)
        return status;
    }
    else if (keyword == "add")
    {
      if (tokens.size() < 4u || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "add requires '<integer|bool|text> <field> ...'");
      if (tokens[1].text == "integer")
      {
        if (tokens.size() != 6u || tokens[3].quoted || tokens[4].quoted || tokens[5].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                            "add integer requires '<field> <value> <minimum> <maximum>'");
        operation.kind = CT::Content::PersistenceMigrationOperationKind::AddIntegerField;
        if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.field); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[3], operation.value); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[4], operation.minimum); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[5], operation.maximum); !status)
          return status;
      }
      else if (tokens[1].text == "bool")
      {
        if (tokens.size() != 4u || tokens[3].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                            "add bool requires '<field> <true|false>'");
        operation.kind = CT::Content::PersistenceMigrationOperationKind::AddBooleanField;
        if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.field); !status)
          return status;
        bool value = false;
        if (Core::Status status = ParseBoolField(ctx, *line, tokens[3], value); !status)
          return status;
        operation.value = value ? 1 : 0;
      }
      else if (tokens[1].text == "text")
      {
        if (tokens.size() != 5u || !tokens[3].quoted || tokens[4].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                            "add text requires '<field> \"<default>\" <maximum-bytes>'");
        operation.kind = CT::Content::PersistenceMigrationOperationKind::AddTextField;
        if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.field); !status)
          return status;
        operation.text = tokens[3].text;
        std::uint32_t maxBytes = 0;
        if (Core::Status status = ParsePositiveU32Field(ctx, *line, tokens[4], maxBytes); !status)
          return status;
        operation.maxBytes = maxBytes;
      }
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "unknown add field type '" + tokens[1].text + "'");
    }
    else if (keyword == "transform")
    {
      if (tokens.size() < 4u || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "transform requires '<add|set|clamp> <field> ...'");
      if (tokens[1].text == "add")
      {
        if (tokens.size() != 4u || tokens[3].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                            "transform add requires '<field> <delta>'");
        operation.kind = CT::Content::PersistenceMigrationOperationKind::TransformAdd;
        if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.field); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[3], operation.value); !status)
          return status;
      }
      else if (tokens[1].text == "set")
      {
        if (tokens.size() != 4u || tokens[3].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                            "transform set requires '<field> <value>'");
        operation.kind = CT::Content::PersistenceMigrationOperationKind::TransformSet;
        if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.field); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[3], operation.value); !status)
          return status;
      }
      else if (tokens[1].text == "clamp")
      {
        if (tokens.size() != 5u || tokens[3].quoted || tokens[4].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                            "transform clamp requires '<field> <minimum> <maximum>'");
        operation.kind = CT::Content::PersistenceMigrationOperationKind::TransformClamp;
        if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[2], operation.field); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[3], operation.minimum); !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, *line, tokens[4], operation.maximum); !status)
          return status;
      }
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "unknown transform operation '" + tokens[1].text + "'");
    }
    else if (keyword == "remap")
    {
      if (tokens.size() != 4u || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line->number,
                          "remap requires '<field> <old-content-id> <new-content-id>'");
      operation.kind = CT::Content::PersistenceMigrationOperationKind::RemapReference;
      if (Core::Status status = ParsePersistenceFieldName(ctx, *line, tokens[1], operation.field); !status)
        return status;
      if (Core::Status status = ParsePersistenceID(ctx, *line, tokens[2], operation.oldReference); !status)
        return status;
      if (Core::Status status = ParsePersistenceID(ctx, *line, tokens[3], operation.newReference); !status)
        return status;
    }
    else
    {
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line->number,
                        "unknown persistence migration operation '" + keyword + "'");
    }
    migration.operations.push_back(std::move(operation));
  }
  package.persistenceMigrations.push_back(std::move(migration));
  return Core::Status::Ok();
}

Core::Status ParsePersistenceReplacementLine(const ParserContext& ctx, const Line& line,
                                             const std::vector<Token>& tokens,
                                             CT::Content::ContentPackage& package)
{
  if (tokens.size() != 5u || tokens[1].quoted || tokens[2].quoted || tokens[3].quoted || tokens[4].quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                      "expected 'persistence_replacement <package> <version> <source-namespace> <target-namespace>'");
  CT::Content::PersistenceReplacementDefinition replacement;
  Core::Status status = CT::Content::ParsePackageID(tokens[1].text, replacement.replacedPackage,
                                                     ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, line.number);
  status = CT::Content::PackageVersion::Parse(tokens[2].text, replacement.replacedVersion, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, line.number);
  if (Core::Status namespaceStatus = ParsePersistenceNamespace(ctx, line, tokens[3], replacement.sourceNamespace);
      !namespaceStatus)
    return namespaceStatus;
  if (Core::Status namespaceStatus = ParsePersistenceNamespace(ctx, line, tokens[4], replacement.targetNamespace);
      !namespaceStatus)
    return namespaceStatus;
  package.persistenceReplacements.push_back(std::move(replacement));
  return Core::Status::Ok();
}
