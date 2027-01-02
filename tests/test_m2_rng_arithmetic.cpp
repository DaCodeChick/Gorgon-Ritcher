#include "test_m2_common.hpp"

#include <ct/core/fixed_width.hpp>
#include <ct/sim/rng.hpp>

#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

static_assert(CT::Core::WrapAddU8(250, 10) == 4);
static_assert(CT::Core::WrapSubU24(0u, 1u) == 0xFFFFFFu);
static_assert(CT::Core::WrapMulU32(0x10000u, 0x10000u) == 0u);
constexpr bool CheckedAddBoundaryIsConstantEvaluable()
{
  std::int64_t out = 0;
  return CT::Core::CheckedAddI64(1, 2, out) && out == 3 &&
         !CT::Core::CheckedAddI64(std::numeric_limits<std::int64_t>::max(), 1, out) && out == 3;
}
static_assert(CheckedAddBoundaryIsConstantEvaluable());
static_assert(CT::Sim::RandomStream(0).NextU64() == 0xE220A8397B1DCDAFULL);
constexpr bool RandomStreamStateIsConstantEvaluable()
{
  CT::Sim::RandomStream stream(42);
  const std::uint64_t initial = stream.State();
  const std::uint64_t first = stream.NextU64();
  stream.RestoreState(initial);
  return initial == 42u && first == 0xBDD732262FEB6E95ULL && stream.State() == 42u && stream.NextU64() == first;
}
static_assert(RandomStreamStateIsConstantEvaluable());

namespace
{

bool TestFixedWidth()
{
  using namespace CT::Core;

  TEST_CHECK(WrapAddU8(250, 10) == 4);
  TEST_CHECK(WrapSubU8(3, 5) == 254);
  TEST_CHECK(WrapMulU8(20, 20) == 144);

  TEST_CHECK(WrapAddU16(65530, 10) == 4);
  TEST_CHECK(WrapSubU16(3, 5) == 65534);
  TEST_CHECK(WrapMulU16(300, 300) == 24464);

  TEST_CHECK(WrapAddU24(0xFFFFFFu, 2u) == 1u);
  TEST_CHECK(WrapSubU24(0u, 1u) == 0xFFFFFFu);
  TEST_CHECK(WrapMulU24(0x123456u, 0x10u) == 0x234560u);

  TEST_CHECK(WrapAddU32(0xFFFFFFFEu, 3u) == 1u);
  TEST_CHECK(WrapSubU32(1u, 2u) == 0xFFFFFFFFu);
  TEST_CHECK(WrapMulU32(0x10000u, 0x10000u) == 0u);

  constexpr std::uint64_t Max64 = std::numeric_limits<std::uint64_t>::max();
  TEST_CHECK(WrapAddU64(Max64, 1u) == 0u);
  TEST_CHECK(WrapSubU64(0u, 1u) == Max64);
  TEST_CHECK(WrapMulU64(0x100000000ULL, 0x100000000ULL) == 0u);

  std::uint32_t u32Out = 77u;
  TEST_OK(ClampU32(5u, 10u, 20u, u32Out));
  TEST_CHECK(u32Out == 10u);
  TEST_OK(ClampU32(25u, 10u, 20u, u32Out));
  TEST_CHECK(u32Out == 20u);
  TEST_OK(ClampU32(15u, 10u, 20u, u32Out));
  TEST_CHECK(u32Out == 15u);
  u32Out = 77u;
  TEST_ERROR(ClampU32(15u, 20u, 10u, u32Out), ErrorCategory::Validation, "arithmetic.invalid_range");
  TEST_CHECK(u32Out == 77u);

  std::int32_t i32Out = 55;
  TEST_OK(ClampI32(-20, -10, 10, i32Out));
  TEST_CHECK(i32Out == -10);
  TEST_OK(ClampI32(20, -10, 10, i32Out));
  TEST_CHECK(i32Out == 10);
  i32Out = 55;
  TEST_ERROR(ClampI32(0, 10, -10, i32Out), ErrorCategory::Validation, "arithmetic.invalid_range");
  TEST_CHECK(i32Out == 55);

  TEST_OK(TruncDivI32(7, 3, i32Out));
  TEST_CHECK(i32Out == 2);
  TEST_OK(TruncDivI32(-7, 3, i32Out));
  TEST_CHECK(i32Out == -2);
  TEST_OK(TruncDivI32(7, -3, i32Out));
  TEST_CHECK(i32Out == -2);
  TEST_OK(TruncDivI32(-7, -3, i32Out));
  TEST_CHECK(i32Out == 2);
  TEST_OK(TruncDivI32(0, 5, i32Out));
  TEST_CHECK(i32Out == 0);

  i32Out = 66;
  TEST_ERROR(TruncDivI32(7, 0, i32Out), ErrorCategory::Validation, "arithmetic.division_by_zero");
  TEST_CHECK(i32Out == 66);
  TEST_ERROR(TruncDivI32(std::numeric_limits<std::int32_t>::min(), -1, i32Out), ErrorCategory::Validation,
             "arithmetic.result_out_of_range");
  TEST_CHECK(i32Out == 66);

  TEST_OK(RoundHalfAwayDivI32(5, 2, i32Out));
  TEST_CHECK(i32Out == 3);
  TEST_OK(RoundHalfAwayDivI32(-5, 2, i32Out));
  TEST_CHECK(i32Out == -3);
  TEST_OK(RoundHalfAwayDivI32(4, 2, i32Out));
  TEST_CHECK(i32Out == 2);
  TEST_OK(RoundHalfAwayDivI32(1, 3, i32Out));
  TEST_CHECK(i32Out == 0);
  TEST_OK(RoundHalfAwayDivI32(-1, 3, i32Out));
  TEST_CHECK(i32Out == 0);
  TEST_OK(RoundHalfAwayDivI32(8, 3, i32Out));
  TEST_CHECK(i32Out == 3);
  TEST_OK(RoundHalfAwayDivI32(-8, 3, i32Out));
  TEST_CHECK(i32Out == -3);

  i32Out = 88;
  TEST_ERROR(RoundHalfAwayDivI32(1, 0, i32Out), ErrorCategory::Validation, "arithmetic.division_by_zero");
  TEST_CHECK(i32Out == 88);
  TEST_ERROR(RoundHalfAwayDivI32(std::numeric_limits<std::int32_t>::min(), -1, i32Out), ErrorCategory::Validation,
             "arithmetic.result_out_of_range");
  TEST_CHECK(i32Out == 88);
  return true;
}

bool TestRandomStream()
{
  using CT::Core::ErrorCategory;
  using CT::Sim::RandomStream;

  RandomStream zero(0);
  const std::uint64_t expectedZero[] = {
    0xE220A8397B1DCDAFULL, 0x6E789E6AA1B965F4ULL, 0x06C45D188009454FULL, 0xF88BB8A8724C81ECULL, 0x1B39896A51A8749BULL,
  };
  for (const std::uint64_t expected : expectedZero)
    TEST_CHECK(zero.NextU64() == expected);

  RandomStream seed42(42);
  TEST_CHECK(seed42.NextU64() == 0xBDD732262FEB6E95ULL);
  TEST_CHECK(seed42.NextU64() == 0x28EFE333B266F103ULL);

  RandomStream restored(0);
  const std::uint64_t initialState = restored.State();
  TEST_CHECK(initialState == 0u);
  TEST_CHECK(restored.NextU64() == expectedZero[0]);
  TEST_CHECK(restored.State() != initialState);
  restored.RestoreState(initialState);
  TEST_CHECK(restored.NextU64() == expectedZero[0]);

  std::uint64_t out = 99;
  RandomStream invalid(0);
  const std::uint64_t beforeInvalid = invalid.State();
  TEST_ERROR(invalid.NextBounded(0, out), ErrorCategory::Validation, "rng.invalid_bound");
  TEST_CHECK(out == 99);
  TEST_CHECK(invalid.State() == beforeInvalid);
  TEST_OK(invalid.NextBounded(1, out));
  TEST_CHECK(out == 0);
  TEST_CHECK(invalid.State() == beforeInvalid);

  RandomStream bounded(0);
  const std::uint64_t expectedSix[] = {1, 0, 1, 4, 1, 0};
  for (const std::uint64_t expected : expectedSix)
  {
    TEST_OK(bounded.NextBounded(6, out));
    TEST_CHECK(out == expected);
    TEST_CHECK(out < 6);
  }
  TEST_CHECK(bounded.State() == 0xb54cda58fbbee87eULL);

  RandomStream boundedTen(0);
  const std::uint64_t expectedTen[] = {5, 0, 9, 4, 7, 0};
  for (const std::uint64_t expected : expectedTen)
  {
    TEST_OK(boundedTen.NextBounded(10, out));
    TEST_CHECK(out == expected);
  }
  TEST_CHECK(boundedTen.State() == 0xb54cda58fbbee87eULL);

  RandomStream wide(0);
  TEST_OK(wide.NextBounded(std::numeric_limits<std::uint64_t>::max(), out));
  TEST_CHECK(out == 16294208416658607535ULL);
  TEST_OK(wide.NextBounded(std::numeric_limits<std::uint64_t>::max(), out));
  TEST_CHECK(out == 7960286522194355700ULL);
  return true;
}

bool TestRNGService()
{
  using CT::Core::ErrorCategory;
  using CT::Sim::RNGService;
  using CT::Sim::RNGStreamSnapshot;

  RNGService service;
  TEST_OK(service.AddStream("field", 100));
  TEST_OK(service.AddStream("battle", 200));
  TEST_CHECK(service.StreamCount() == 2);
  TEST_ERROR(service.AddStream("field", 300), ErrorCategory::Validation, "rng.duplicate_stream");
  TEST_ERROR(service.AddStream("", 300), ErrorCategory::Validation, "rng.invalid_name");
  TEST_CHECK(service.StreamCount() == 2);

  std::uint64_t out = 0;
  TEST_OK(service.NextU64("field", out));
  TEST_CHECK(out == 0x23259B94F13CF544ULL);
  TEST_OK(service.NextU64("battle", out));
  TEST_CHECK(out == 0x3F13F4E3C8C592C9ULL);
  TEST_OK(service.NextU64("field", out));
  TEST_CHECK(out == 0x03BC38D6C6B89FE4ULL);

  out = 77;
  TEST_ERROR(service.NextU64("missing", out), ErrorCategory::Validation, "rng.unknown_stream");
  TEST_CHECK(out == 77);
  TEST_ERROR(service.NextBounded("field", 0, out), ErrorCategory::Validation, "rng.invalid_bound");
  TEST_CHECK(out == 77);

  std::uint64_t fieldState = 0;
  TEST_OK(service.State("field", fieldState));
  TEST_OK(service.RestoreState("field", 100));
  TEST_OK(service.NextU64("field", out));
  TEST_CHECK(out == 0x23259B94F13CF544ULL);
  TEST_OK(service.State("field", fieldState));
  TEST_CHECK(fieldState != 100u);

  std::uint64_t battleState = 0;
  TEST_OK(service.State("battle", battleState));
  TEST_CHECK(battleState != 200u);

  const std::vector<RNGStreamSnapshot> snapshot = service.Capture();
  TEST_CHECK(snapshot.size() == 2);
  TEST_CHECK(snapshot[0].name == "battle");
  TEST_CHECK(snapshot[1].name == "field");
  TEST_OK(service.ValidateSnapshot(snapshot));
  TEST_OK(service.Restore(snapshot));

  std::vector<RNGStreamSnapshot> tampered = snapshot;
  tampered[1].seed ^= 1u;
  TEST_ERROR(service.ValidateSnapshot(tampered), ErrorCategory::Validation, "rng.snapshot_mismatch");
  TEST_ERROR(service.Restore(tampered), ErrorCategory::Validation, "rng.snapshot_mismatch");

  TEST_OK(service.RestoreState("battle", 200));
  TEST_OK(service.Restore(snapshot));
  TEST_OK(service.NextU64("battle", out));
  TEST_CHECK(out == 0xA765439124F7D3D9ULL);

  // Separately owned streams initialized with identical seeds produce
  // identical sequences; separate ownership is not statistical independence.
  RNGService identicalSeeds;
  TEST_OK(identicalSeeds.AddStream("stream-a", 424242));
  TEST_OK(identicalSeeds.AddStream("stream-b", 424242));
  for (int draw = 0; draw < 4; ++draw)
  {
    std::uint64_t valueA = 0;
    std::uint64_t valueB = 0;
    TEST_OK(identicalSeeds.NextU64("stream-a", valueA));
    TEST_OK(identicalSeeds.NextU64("stream-b", valueB));
    TEST_CHECK(valueA == valueB);
  }
  std::uint64_t boundedA = 0;
  std::uint64_t boundedB = 0;
  TEST_OK(identicalSeeds.NextBounded("stream-a", 10, boundedA));
  TEST_OK(identicalSeeds.NextBounded("stream-b", 10, boundedB));
  TEST_CHECK(boundedA == boundedB);
  return true;
}

} // namespace

int main()
{
  if (!TestFixedWidth())
    return 1;
  if (!TestRandomStream())
    return 2;
  if (!TestRNGService())
    return 3;
  return 0;
}
