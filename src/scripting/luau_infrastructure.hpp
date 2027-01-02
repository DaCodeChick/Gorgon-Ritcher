#pragma once

#include <ct/core/status.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <cstddef>
#include <lua.h>
#include <string>
#include <string_view>
#include <vector>

/// @brief Private shared Luau VM infrastructure used by both scripting runtimes.
///
/// This header is not part of the public include hierarchy. It centralizes mechanisms
/// that are identical across the event and rule-hook runtimes while leaving sandbox
/// policy, context lifecycle, execution scheduling and interrupt budgets runtime-owned.
namespace ct::scripting::detail
{

/// @brief Tracking allocator state for one Luau VM heap.
struct LuauAllocState final
{
  /// Current allocated byte count.
  std::size_t bytes{0};
  /// Highest observed allocated byte count.
  std::size_t peak{0};
  /// Hard limit when enabled.
  std::size_t limit{0};
  /// Whether the hard limit is currently enforced.
  bool limit_enabled{false};
  /// Whether an allocation was rejected by the hard limit.
  bool limit_hit{false};
};

/// @brief Luau allocator callback with byte accounting and optional hard limit.
/// @param userdata Pointer to `LuauAllocState`.
/// @param pointer Existing allocation or null.
/// @param old_size Previous allocation size reported by Luau.
/// @param new_size Requested allocation size, or zero to free.
/// @return Allocated pointer, or null on failure/limit rejection.
[[nodiscard]] void* luau_tracked_alloc(void* userdata, void* pointer, std::size_t old_size,
                                       std::size_t new_size) noexcept;

/// @brief Builds a validation-category scripting diagnostic status.
/// @param code Stable diagnostic code.
/// @param message Diagnostic message.
/// @return Error status with validation category.
[[nodiscard]] core::Status luau_validation_error(std::string code, std::string message);

/// @brief Builds a resource-exhausted scripting diagnostic status.
/// @param code Stable diagnostic code.
/// @param message Diagnostic message.
/// @return Error status with resource_exhausted category.
[[nodiscard]] core::Status luau_resource_error(std::string code, std::string message);

/// @brief Replaces ASCII control bytes with spaces and bounds diagnostic text length.
/// @param text Input diagnostic text.
/// @param limit Maximum output byte count.
/// @return Bounded single-line diagnostic excerpt.
[[nodiscard]] std::string luau_bounded_excerpt(std::string_view text, std::size_t limit);

/// @brief Removes one global binding from a Luau global table.
/// @param vm Luau state whose global table is updated.
/// @param name Global name to clear.
void luau_remove_global(lua_State* vm, const char* name);

/// @brief How a VM wires its interrupt callback and memory limit.
struct LuauVmSetup final
{
  /// Maximum permitted VM heap bytes.
  std::size_t max_memory_bytes{0};
  /// Opaque pointer installed as callback userdata.
  void* callbacks_userdata{nullptr};
  /// Runtime-specific interrupt callback.
  void (*interrupt)(lua_State*, int){nullptr};
};

/// @brief Creates a Luau VM with the common restricted-library base and heap limit.
///
/// The function opens standard libraries, removes the common dangerous or nondeterministic
/// globals (`os`, `debug`, `print`, environment/loading helpers and math RNG functions),
/// applies `luaL_sandbox`, installs the caller's interrupt callback and enforces the
/// memory limit. Runtime-specific host libraries and capability checks remain caller-owned.
/// @param alloc Allocator accounting state owned by the caller's runtime.
/// @param setup VM callback and memory configuration.
/// @param out Receives the created VM only on success.
/// @return Status::ok(); resource_exhausted/`script.memory_budget_exhausted` or
/// validation/`script.vm_init_failed`.
[[nodiscard]] core::Status create_sandboxed_luau_vm(LuauAllocState& alloc, const LuauVmSetup& setup, lua_State*& out);

/// @brief Compiles validated Luau source text into bytecode with size and artifact bounds.
/// @param source Script source text.
/// @param limits Execution source, compiled-byte and diagnostic limits.
/// @param bytecode Receives compiled bytecode only on success.
/// @return Status::ok(); resource_exhausted/`script.source_limit_exceeded`,
/// `script.memory_budget_exhausted` or `script.compiled_limit_exceeded`;
/// validation/`script.compile_failed`.
[[nodiscard]] core::Status compile_luau_source(std::string_view source, const ExecutionLimits& limits,
                                               std::vector<char>& bytecode);

} // namespace ct::scripting::detail
