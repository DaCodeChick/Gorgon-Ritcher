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
namespace CT::Scripting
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
  bool limitEnabled{false};
  /// Whether an allocation was rejected by the hard limit.
  bool limitHit{false};
};

/// @brief Luau allocator callback with byte accounting and optional hard limit.
/// @param userdata Pointer to `LuauAllocState`.
/// @param pointer Existing allocation or null.
/// @param oldSize Previous allocation size reported by Luau.
/// @param newSize Requested allocation size, or zero to free.
/// @return Allocated pointer, or null on failure/limit rejection.
[[nodiscard]] void* LuauTrackedAlloc(void* userdata, void* pointer, std::size_t oldSize, std::size_t newSize) noexcept;

/// @brief Builds a validation-category scripting diagnostic status.
/// @param code Stable diagnostic code.
/// @param message Diagnostic message.
/// @return Error status with validation category.
[[nodiscard]] Core::Status LuauValidationError(std::string code, std::string message);

/// @brief Builds a resource-exhausted scripting diagnostic status.
/// @param code Stable diagnostic code.
/// @param message Diagnostic message.
/// @return Error status with resource_exhausted category.
[[nodiscard]] Core::Status LuauResourceError(std::string code, std::string message);

/// @brief Replaces ASCII control bytes with spaces and bounds diagnostic text length.
/// @param text Input diagnostic text.
/// @param limit Maximum output byte count.
/// @return Bounded single-line diagnostic excerpt.
[[nodiscard]] std::string LuauBoundedExcerpt(std::string_view text, std::size_t limit);

/// @brief Removes one global binding from a Luau global table.
/// @param vm Luau state whose global table is updated.
/// @param name Global name to clear.
void LuauRemoveGlobal(lua_State* vm, const char* name);

/// @brief How a VM wires its interrupt callback and memory limit.
struct LuauVMSetup final
{
  /// Maximum permitted VM heap bytes.
  std::size_t maxMemoryBytes{0};
  /// Opaque pointer installed as callback userdata.
  void* callbacksUserdata{nullptr};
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
/// @return Status::Ok(); resource_exhausted/`script.memory_budget_exhausted` or
/// validation/`script.vm_init_failed`.
[[nodiscard]] Core::Status CreateSandboxedLuauVM(LuauAllocState& alloc, const LuauVMSetup& setup, lua_State*& out);

/// @brief Compiles validated Luau source text into bytecode with size and artifact bounds.
/// @param source Script source text.
/// @param limits Execution source, compiled-byte and diagnostic limits.
/// @param bytecode Cleared before validation; receives compiled bytecode only on success (empty on failure).
/// @return Status::Ok(); resource_exhausted/`script.source_limit_exceeded`,
/// `script.memory_budget_exhausted` or `script.compiled_limit_exceeded`;
/// validation/`script.compile_failed`.
[[nodiscard]] Core::Status CompileLuauSource(std::string_view source, const ExecutionLimits& limits,
                                             std::vector<char>& bytecode);

} // namespace CT::Scripting
