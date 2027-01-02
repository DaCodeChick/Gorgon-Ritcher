#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/// @brief Typed script and event content families for host-managed scripted behavior.
namespace CT::Content
{

/// @brief Canonical family name for authored Luau script definitions.
inline constexpr std::string_view ScriptDefinitionFamily = "script.definition";
/// @brief Canonical family name for authored event trigger definitions.
inline constexpr std::string_view EventDefinitionFamily = "event.definition";
/// @brief Current host API version implemented by the engine for authored scripts.
inline constexpr std::uint32_t ScriptHostAPIVersion = 4u;
/// @brief Oldest host API version still accepted for existing authored scripts.
inline constexpr std::uint32_t MinScriptHostAPIVersion = 1u;

/// @brief Execution subject scope of an event definition.
enum class EventContextKind : std::uint8_t
{
  /// Event executes with campaign session scope and no actor subject.
  Campaign,
  /// Event executes with an explicit live actor entity subject.
  Actor,
};

/// @brief Returns the canonical lowercase event context kind name.
/// @param kind Context kind.
/// @return Static string such as `"campaign"` or `"actor"`.
[[nodiscard]] const char* ToString(EventContextKind kind) noexcept;

/// @brief Validated Luau source text associated with a normalized relative path.
///
/// The path is a logical content-relative identifier, not a host absolute path. Runtime
/// options carry validated sources separately from resolved immutable content.
struct ScriptSource final
{
  /// Safe relative forward-slash source path within an ingested content root.
  std::string path{};
  /// Validated UTF-8 source text.
  std::string text{};

  friend bool operator==(const ScriptSource&, const ScriptSource&) = default;
};

/// @brief Typed authored script definition referencing an external Luau source file.
///
/// The identity must use family `script.definition`. `source` is a normalized relative
/// forward-slash path resolved against the trusted content ingestion root, never an
/// absolute host path. `entry` names a global function path made of dot-separated
/// identifiers. `requestedCapabilities` are declarations only; effective authority is
/// computed by trusted host policy in the execution runtime. `hostAPIVersion` declares
/// the engine host API contract required by the script and is independent of the Luau
/// compiler or VM version.
struct ScriptDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Normalized relative forward-slash source path ending in `.luau`.
  std::string source{};
  /// Dot-separated identifier path of the entry function.
  std::string entry{};
  /// Required engine host API version.
  std::uint32_t hostAPIVersion{ScriptHostAPIVersion};
  /// Declared requested capability tokens; declarations grant no authority.
  std::vector<std::string> requestedCapabilities{};

  friend bool operator==(const ScriptDefinition&, const ScriptDefinition&) = default;
};

/// @brief Typed authored event definition binding a trigger and context to a script.
///
/// The identity must use family `event.definition`. `trigger` is a bounded lowercase
/// command token that must be unique across resolved content. `script` is a typed
/// reference to an active `script.definition`. `context` selects whether the event is
/// executed with campaign scope or requires a live actor subject.
struct EventDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Lowercase trigger token unique across resolved content.
  std::string trigger{};
  /// Execution subject scope.
  EventContextKind context{EventContextKind::Campaign};
  /// Typed reference to a script definition.
  ContentReference script{};

  friend bool operator==(const EventDefinition&, const EventDefinition&) = default;
};

/// @brief Validates a normalized relative forward-slash script source path.
/// @param source Candidate path; must end in `.luau` and contain only safe relative
/// components without empty, `.` or `..` segments or control bytes.
/// @param limits Structural limits.
/// @return Status::Ok(); validation/`content.invalid_script_source` for an unsafe path.
[[nodiscard]] Core::Status ValidateScriptSourcePath(std::string_view source, const ContentLimits& limits = {});

/// @brief Validates a script entry global function path.
/// @param entry Dot-separated Luau identifier path.
/// @param limits Structural limits.
/// @return Status::Ok(); validation/`content.invalid_script_entry` for an invalid entry.
[[nodiscard]] Core::Status ValidateScriptEntry(std::string_view entry, const ContentLimits& limits = {});

/// @brief Validates a requested capability token.
/// @param token Lowercase dot-separated capability token.
/// @param limits Structural limits.
/// @return Status::Ok(); validation/`content.invalid_capability_token` for an invalid token.
[[nodiscard]] Core::Status ValidateCapabilityToken(std::string_view token, const ContentLimits& limits = {});

/// @brief Validates an event trigger token.
/// @param trigger Lowercase token made of letters, digits and underscores.
/// @param limits Structural limits.
/// @return Status::Ok(); validation/`content.invalid_event_trigger` for an invalid trigger.
[[nodiscard]] Core::Status ValidateEventTrigger(std::string_view trigger, const ContentLimits& limits = {});

/// @brief Validates the structural shape of a brand new script definition.
/// @param definition Definition to validate.
/// @param limits Structural limits.
/// @return Status::Ok(); family, label, source path, entry, host API version or capability
/// validation status.
[[nodiscard]] Core::Status ValidateNewScriptDefinition(const ScriptDefinition& definition,
                                                       const ContentLimits& limits = {});

/// @brief Validates the structural shape of a brand new event definition.
/// @param definition Definition to validate.
/// @param limits Structural limits.
/// @return Status::Ok(); family, label, trigger or reference validation status.
[[nodiscard]] Core::Status ValidateNewEventDefinition(const EventDefinition& definition,
                                                      const ContentLimits& limits = {});

/// @brief Validates a script payload independent of its identity.
/// @param label Display label.
/// @param description Optional description.
/// @param source Relative source path.
/// @param entry Entry function path.
/// @param hostAPIVersion Required host API version.
/// @param capabilities Requested capability tokens.
/// @param limits Structural limits.
/// @return Status::Ok() or the first payload validation status.
[[nodiscard]] Core::Status ValidateScriptDefinitionPayload(std::string_view label, std::string_view description,
                                                           std::string_view source, std::string_view entry,
                                                           std::uint32_t hostAPIVersion,
                                                           const std::vector<std::string>& capabilities,
                                                           const ContentLimits& limits = {});

/// @brief Validates an event payload independent of its identity.
/// @param label Display label.
/// @param description Optional description.
/// @param trigger Trigger token.
/// @param context Execution subject scope.
/// @param script Typed script reference.
/// @param limits Structural limits.
/// @return Status::Ok() or the first payload validation status.
[[nodiscard]] Core::Status ValidateEventDefinitionPayload(std::string_view label, std::string_view description,
                                                          std::string_view trigger, EventContextKind context,
                                                          const ContentReference& script,
                                                          const ContentLimits& limits = {});

} // namespace CT::Content
