#include <ct/content/persistence_definition.hpp>
#include <ct/core/status.hpp>

namespace CT::Content
{

const char* ToString(PersistenceFieldType type) noexcept
{
  switch (type)
  {
    case PersistenceFieldType::Integer:
      return "integer";
    case PersistenceFieldType::Boolean:
      return "bool";
    case PersistenceFieldType::Text:
      return "text";
    case PersistenceFieldType::Reference:
      return "reference";
  }
  return "integer";
}

Core::Status ParsePersistenceFieldType(std::string_view text, PersistenceFieldType& out)
{
  if (text == "integer")
  {
    out = PersistenceFieldType::Integer;
    return Core::Status::Ok();
  }
  if (text == "bool")
  {
    out = PersistenceFieldType::Boolean;
    return Core::Status::Ok();
  }
  if (text == "text")
  {
    out = PersistenceFieldType::Text;
    return Core::Status::Ok();
  }
  if (text == "reference")
  {
    out = PersistenceFieldType::Reference;
    return Core::Status::Ok();
  }
  return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_persistence_schema",
                             "Unknown persistence field type '" + std::string(text) + "'");
}

} // namespace CT::Content
