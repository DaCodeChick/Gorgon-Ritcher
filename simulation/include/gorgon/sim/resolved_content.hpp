#pragma once

#include <cstdint>
#include <string>
#include <utility>

namespace ct::sim
{

// M2 synthetic immutable boundary only. M3 replaces this placeholder boundary
// with real content identities, resolution and composition.
class ResolvedContent final
{
public:
  ResolvedContent(std::string revision, std::int64_t initial_counter)
      : revision_(std::move(revision)), initial_counter_(initial_counter)
  {
  }

  [[nodiscard]] const std::string& revision() const noexcept { return revision_; }
  [[nodiscard]] std::int64_t initial_counter() const noexcept { return initial_counter_; }

  friend bool operator==(const ResolvedContent&, const ResolvedContent&) = default;

private:
  std::string revision_;
  std::int64_t initial_counter_{0};
};

}  // namespace ct::sim
