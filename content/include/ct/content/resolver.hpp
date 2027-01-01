#pragma once

#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>

#include <memory>

/// @brief Deterministic content dependency resolution and composition.
namespace ct::content
{

/// @brief Resolves a profile against a validated catalog into immutable content.
///
/// Resolution is deterministic and independent of catalog insertion order, profile root
/// order, package vector declaration order, pointer values and container iteration
/// order. The algorithm:
/// 1. Validates the profile and selected roots, then performs dependency-first depth-first
///    traversal with sorted roots and sorted dependency edges. Required missing packages,
///    present-but-incompatible versions and dependency cycles fail deterministically.
/// 2. Collects base definitions, verifies owned namespaces, rejects namespace ownership
///    conflicts and duplicate definitions, and validates base references for family,
///    visibility and existence.
/// 3. Validates explicit composition operations against visible base definitions,
///    rejects overlapping modifications unless modifier packages are pairwise ordered by
///    dependency reachability, and applies operations in dependency-first order.
/// 4. Validates final references (rejecting unresolved, disabled or removed targets) and
///    constructs immutable sorted resolved content plus canonical semantic and provenance
///    traces.
///
/// @param catalog Validated package catalog. All selected packages are revalidated
/// against `options.limits` defensively.
/// @param profile Named root selection; duplicate or malformed roots are rejected.
/// @param out Receives a new immutable result only on success. On any non-ok status the
/// output is unchanged, preserving previously valid content; allocation failure
/// propagates without a universal rollback claim.
/// @param options Resolution validation options and limits.
/// @return Status::ok(); validation diagnostics for malformed profile, missing or
/// incompatible dependencies, cycles, namespace/duplicate conflicts, invalid references,
/// visibility violations, composition conflicts or unavailable targets; resource_exhausted/
/// `content.limit_exceeded` when a configured limit is exceeded.
[[nodiscard]] core::Status resolve_content(const PackageCatalog& catalog, const ContentProfile& profile,
                                           std::shared_ptr<const ResolvedContent>& out,
                                           const ResolutionOptions& options = {});

} // namespace ct::content
