#pragma once

#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/// @brief Capability-mediated pure rule-hook execution.
namespace ct::scripting
{

/// @brief Value kinds accepted by rule-hook inputs and outputs.
enum class RuleHookValueKind : std::uint8_t
{
  /// Signed 64-bit integer.
  integer,
  /// Boolean.
  boolean,
  /// Bounded UTF-8-free printable text.
  string,
  /// Bounded ordered list of signed 64-bit integers.
  integers,
};

/// @brief One typed, bounded rule-hook value.
struct RuleHookValue final
{
  /// Active kind.
  RuleHookValueKind kind{RuleHookValueKind::integer};
  /// Integer payload when kind is integer.
  std::int64_t integer{0};
  /// Boolean payload when kind is boolean.
  bool boolean{false};
  /// Text payload when kind is string.
  std::string text{};
  /// Integer list payload when kind is integers.
  std::vector<std::int64_t> integers{};

  /// @brief Constructs an integer value.
  [[nodiscard]] static RuleHookValue from_integer(std::int64_t value);
  /// @brief Constructs a boolean value.
  [[nodiscard]] static RuleHookValue from_boolean(bool value);
  /// @brief Constructs a string value.
  [[nodiscard]] static RuleHookValue from_string(std::string value);
  /// @brief Constructs an integer-list value.
  [[nodiscard]] static RuleHookValue from_integers(std::vector<std::int64_t> value);
};

/// @brief Named input field passed to a rule hook.
struct RuleHookField final
{
  /// Unique field name.
  std::string name{};
  /// Typed value.
  RuleHookValue value{};
};

/// @brief Typed hook input collection in deterministic field order.
using RuleHookInput = std::vector<RuleHookField>;

/// @brief Resource limits for one rule hook runtime.
struct RuleHookLimits final
{
  /// Shared execution limits for source, compiled artifact and VM memory accounting.
  ExecutionLimits execution{};
  /// Maximum total hook invocations accepted by the runtime.
  std::size_t max_hook_calls{50000};
  /// Maximum input fields per invocation.
  std::size_t max_input_fields{512};
  /// Maximum integer-list output length and input integer-list length.
  std::size_t max_integers{512};
  /// Maximum string output length in bytes.
  std::size_t max_string_bytes{256};
};

/// @brief Resource and invocation statistics for one rule hook runtime.
struct RuleHookStats final
{
  /// Total hook invocations completed or attempted.
  std::uint64_t invocations{0};
  /// Cumulative Luau interrupt safepoint callbacks.
  std::uint64_t safepoints_total{0};
  /// Current shared VM allocation bytes.
  std::size_t vm_memory_bytes{0};
  /// Peak shared VM allocation bytes.
  std::size_t vm_peak_memory_bytes{0};
  /// Compiled artifact bytes retained.
  std::size_t compiled_bytes{0};
  /// Effective capability mask.
  CapabilityMask capabilities{0};
};

/// @brief Host-managed Luau VM for pure capability-mediated rule hooks.
///
/// The runtime exposes no engine pointers, ECS access, filesystem, OS handles or
/// authoritative RNG. Rules scripts supply pure functions over typed bounded inputs.
class RuleRuntime final
{
public:
  /// @brief Constructs an uninitialized runtime.
  RuleRuntime() = default;
  /// @brief Releases the shared VM and thread resources.
  ~RuleRuntime();
  /// @brief Copy construction is not supported.
  RuleRuntime(const RuleRuntime&) = delete;
  /// @brief Copy assignment is not supported.
  RuleRuntime& operator=(const RuleRuntime&) = delete;
  /// @brief Transfers runtime ownership; the source becomes uninitialized.
  RuleRuntime(RuleRuntime&&) noexcept;
  /// @brief Transfers runtime ownership; the source becomes uninitialized.
  RuleRuntime& operator=(RuleRuntime&&) noexcept;
  /// @brief Releases the runtime and its shared VM.
  void reset() noexcept;

  /// @brief Creates a rule runtime for one script definition.
  /// @param resolved Resolved content containing the script and source-independent definitions.
  /// @param script_id Script definition identity.
  /// @param sources Script sources keyed by normalized relative path.
  /// @param grants Trusted capability grants; must include `rules.hook` for `script_id`.
  /// @param limits Resource limits.
  /// @param out Receives the runtime only on success.
  /// @return Status::ok(); validation/`script.invalid_content`, `script.unsupported_host_api`,
  /// `script.unknown_capability`, `script.missing_capability`, `script.missing_source`,
  /// `script.compile_failed`, `script.load_failed`, `script.entry_missing`; refused/`script.invalid_grant`;
  /// resource_exhausted for budget failures.
  [[nodiscard]] static core::Status create(const content::ResolvedContent& resolved,
                                           const content::ContentId& script_id,
                                           const std::vector<content::ScriptSource>& sources,
                                           const std::vector<CapabilityGrant>& grants, const RuleHookLimits& limits,
                                           std::unique_ptr<RuleRuntime>& out);

  /// @brief Invokes one named pure hook function.
  /// @param function Lowercase identifier of a global script function.
  /// @param input Typed bounded input fields.
  /// @param out Receives the typed output only on success.
  /// @return Status::ok() or a structured validation/resource status.
  [[nodiscard]] core::Status invoke(std::string_view function, const RuleHookInput& input, RuleHookValue& out);

  /// @brief Returns whether a global hook function exists in the loaded script.
  /// @param function Lowercase identifier.
  /// @return True when the global is a Luau function.
  [[nodiscard]] bool has_function(std::string_view function) const noexcept;

  /// @brief Returns cumulative resource and invocation statistics.
  [[nodiscard]] RuleHookStats stats() const noexcept;
  /// @brief Returns the script identity bound to this runtime.
  [[nodiscard]] const content::ContentId& script_id() const noexcept;
  /// @brief Returns the configured limits.
  [[nodiscard]] const RuleHookLimits& limits() const noexcept;

private:
  /// @cond INTERNAL
  struct Impl;
  std::unique_ptr<Impl> impl_{};
  /// @endcond
};

} // namespace ct::scripting
