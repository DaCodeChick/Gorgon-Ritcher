#include "test_m2_common.hpp"

#include <ct/core/fixed_width.hpp>
#include <ct/sim/rng.hpp>

#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

static_assert(ct::core::wrap_add_u8(250, 10) == 4);
static_assert(ct::core::wrap_sub_u24(0u, 1u) == 0xFFFFFFu);
static_assert(ct::core::wrap_mul_u32(0x10000u, 0x10000u) == 0u);
constexpr bool checked_add_boundary_is_constant_evaluable()
{
  std::int64_t out = 0;
  return ct::core::checked_add_i64(1, 2, out) && out == 3 &&
         !ct::core::checked_add_i64(std::numeric_limits<std::int64_t>::max(), 1, out) && out == 3;
}
static_assert(checked_add_boundary_is_constant_evaluable());
static_assert(ct::sim::RandomStream(0).next_u64() == 0xE220A8397B1DCDAFULL);
constexpr bool random_stream_state_is_constant_evaluable()
{
  ct::sim::RandomStream stream(42);
  const std::uint64_t initial = stream.state();
  const std::uint64_t first = stream.next_u64();
  stream.restore_state(initial);
  return initial == 42u && first == 0xBDD732262FEB6E95ULL && stream.state() == 42u && stream.next_u64() == first;
}
static_assert(random_stream_state_is_constant_evaluable());

namespace
{

bool test_fixed_width()
{
  using namespace ct::core;

  TEST_CHECK(wrap_add_u8(250, 10) == 4);
  TEST_CHECK(wrap_sub_u8(3, 5) == 254);
  TEST_CHECK(wrap_mul_u8(20, 20) == 144);

  TEST_CHECK(wrap_add_u16(65530, 10) == 4);
  TEST_CHECK(wrap_sub_u16(3, 5) == 65534);
  TEST_CHECK(wrap_mul_u16(300, 300) == 24464);

  TEST_CHECK(wrap_add_u24(0xFFFFFFu, 2u) == 1u);
  TEST_CHECK(wrap_sub_u24(0u, 1u) == 0xFFFFFFu);
  TEST_CHECK(wrap_mul_u24(0x123456u, 0x10u) == 0x234560u);

  TEST_CHECK(wrap_add_u32(0xFFFFFFFEu, 3u) == 1u);
  TEST_CHECK(wrap_sub_u32(1u, 2u) == 0xFFFFFFFFu);
  TEST_CHECK(wrap_mul_u32(0x10000u, 0x10000u) == 0u);

  constexpr std::uint64_t max64 = std::numeric_limits<std::uint64_t>::max();
  TEST_CHECK(wrap_add_u64(max64, 1u) == 0u);
  TEST_CHECK(wrap_sub_u64(0u, 1u) == max64);
  TEST_CHECK(wrap_mul_u64(0x100000000ULL, 0x100000000ULL) == 0u);

  std::uint32_t u32_out = 77u;
  TEST_OK(clamp_u32(5u, 10u, 20u, u32_out));
  TEST_CHECK(u32_out == 10u);
  TEST_OK(clamp_u32(25u, 10u, 20u, u32_out));
  TEST_CHECK(u32_out == 20u);
  TEST_OK(clamp_u32(15u, 10u, 20u, u32_out));
  TEST_CHECK(u32_out == 15u);
  u32_out = 77u;
  TEST_ERROR(clamp_u32(15u, 20u, 10u, u32_out), ErrorCategory::validation, "arithmetic.invalid_range");
  TEST_CHECK(u32_out == 77u);

  std::int32_t i32_out = 55;
  TEST_OK(clamp_i32(-20, -10, 10, i32_out));
  TEST_CHECK(i32_out == -10);
  TEST_OK(clamp_i32(20, -10, 10, i32_out));
  TEST_CHECK(i32_out == 10);
  i32_out = 55;
  TEST_ERROR(clamp_i32(0, 10, -10, i32_out), ErrorCategory::validation, "arithmetic.invalid_range");
  TEST_CHECK(i32_out == 55);

  TEST_OK(trunc_div_i32(7, 3, i32_out));
  TEST_CHECK(i32_out == 2);
  TEST_OK(trunc_div_i32(-7, 3, i32_out));
  TEST_CHECK(i32_out == -2);
  TEST_OK(trunc_div_i32(7, -3, i32_out));
  TEST_CHECK(i32_out == -2);
  TEST_OK(trunc_div_i32(-7, -3, i32_out));
  TEST_CHECK(i32_out == 2);
  TEST_OK(trunc_div_i32(0, 5, i32_out));
  TEST_CHECK(i32_out == 0);

  i32_out = 66;
  TEST_ERROR(trunc_div_i32(7, 0, i32_out), ErrorCategory::validation, "arithmetic.division_by_zero");
  TEST_CHECK(i32_out == 66);
  TEST_ERROR(trunc_div_i32(std::numeric_limits<std::int32_t>::min(), -1, i32_out), ErrorCategory::validation,
             "arithmetic.result_out_of_range");
  TEST_CHECK(i32_out == 66);

  TEST_OK(round_half_away_div_i32(5, 2, i32_out));
  TEST_CHECK(i32_out == 3);
  TEST_OK(round_half_away_div_i32(-5, 2, i32_out));
  TEST_CHECK(i32_out == -3);
  TEST_OK(round_half_away_div_i32(4, 2, i32_out));
  TEST_CHECK(i32_out == 2);
  TEST_OK(round_half_away_div_i32(1, 3, i32_out));
  TEST_CHECK(i32_out == 0);
  TEST_OK(round_half_away_div_i32(-1, 3, i32_out));
  TEST_CHECK(i32_out == 0);
  TEST_OK(round_half_away_div_i32(8, 3, i32_out));
  TEST_CHECK(i32_out == 3);
  TEST_OK(round_half_away_div_i32(-8, 3, i32_out));
  TEST_CHECK(i32_out == -3);

  i32_out = 88;
  TEST_ERROR(round_half_away_div_i32(1, 0, i32_out), ErrorCategory::validation, "arithmetic.division_by_zero");
  TEST_CHECK(i32_out == 88);
  TEST_ERROR(round_half_away_div_i32(std::numeric_limits<std::int32_t>::min(), -1, i32_out), ErrorCategory::validation,
             "arithmetic.result_out_of_range");
  TEST_CHECK(i32_out == 88);
  return true;
}

bool test_random_stream()
{
  using ct::core::ErrorCategory;
  using ct::sim::RandomStream;

  RandomStream zero(0);
  const std::uint64_t expected_zero[] = {
    0xE220A8397B1DCDAFULL, 0x6E789E6AA1B965F4ULL, 0x06C45D188009454FULL, 0xF88BB8A8724C81ECULL, 0x1B39896A51A8749BULL,
  };
  for (const std::uint64_t expected : expected_zero)
    TEST_CHECK(zero.next_u64() == expected);

  RandomStream seed42(42);
  TEST_CHECK(seed42.next_u64() == 0xBDD732262FEB6E95ULL);
  TEST_CHECK(seed42.next_u64() == 0x28EFE333B266F103ULL);

  RandomStream restored(0);
  const std::uint64_t initial_state = restored.state();
  TEST_CHECK(initial_state == 0u);
  TEST_CHECK(restored.next_u64() == expected_zero[0]);
  TEST_CHECK(restored.state() != initial_state);
  restored.restore_state(initial_state);
  TEST_CHECK(restored.next_u64() == expected_zero[0]);

  std::uint64_t out = 99;
  RandomStream invalid(0);
  const std::uint64_t before_invalid = invalid.state();
  TEST_ERROR(invalid.next_bounded(0, out), ErrorCategory::validation, "rng.invalid_bound");
  TEST_CHECK(out == 99);
  TEST_CHECK(invalid.state() == before_invalid);
  TEST_OK(invalid.next_bounded(1, out));
  TEST_CHECK(out == 0);
  TEST_CHECK(invalid.state() == before_invalid);

  RandomStream bounded(0);
  const std::uint64_t expected_six[] = {1, 0, 1, 4, 1, 0};
  for (const std::uint64_t expected : expected_six)
  {
    TEST_OK(bounded.next_bounded(6, out));
    TEST_CHECK(out == expected);
    TEST_CHECK(out < 6);
  }
  TEST_CHECK(bounded.state() == 0xb54cda58fbbee87eULL);

  RandomStream bounded_ten(0);
  const std::uint64_t expected_ten[] = {5, 0, 9, 4, 7, 0};
  for (const std::uint64_t expected : expected_ten)
  {
    TEST_OK(bounded_ten.next_bounded(10, out));
    TEST_CHECK(out == expected);
  }
  TEST_CHECK(bounded_ten.state() == 0xb54cda58fbbee87eULL);

  RandomStream wide(0);
  TEST_OK(wide.next_bounded(std::numeric_limits<std::uint64_t>::max(), out));
  TEST_CHECK(out == 16294208416658607535ULL);
  TEST_OK(wide.next_bounded(std::numeric_limits<std::uint64_t>::max(), out));
  TEST_CHECK(out == 7960286522194355700ULL);
  return true;
}

bool test_rng_service()
{
  using ct::core::ErrorCategory;
  using ct::sim::RngService;
  using ct::sim::RngStreamSnapshot;

  RngService service;
  TEST_OK(service.add_stream("field", 100));
  TEST_OK(service.add_stream("battle", 200));
  TEST_CHECK(service.stream_count() == 2);
  TEST_ERROR(service.add_stream("field", 300), ErrorCategory::validation, "rng.duplicate_stream");
  TEST_ERROR(service.add_stream("", 300), ErrorCategory::validation, "rng.invalid_name");
  TEST_CHECK(service.stream_count() == 2);

  std::uint64_t out = 0;
  TEST_OK(service.next_u64("field", out));
  TEST_CHECK(out == 0x23259B94F13CF544ULL);
  TEST_OK(service.next_u64("battle", out));
  TEST_CHECK(out == 0x3F13F4E3C8C592C9ULL);
  TEST_OK(service.next_u64("field", out));
  TEST_CHECK(out == 0x03BC38D6C6B89FE4ULL);

  out = 77;
  TEST_ERROR(service.next_u64("missing", out), ErrorCategory::validation, "rng.unknown_stream");
  TEST_CHECK(out == 77);
  TEST_ERROR(service.next_bounded("field", 0, out), ErrorCategory::validation, "rng.invalid_bound");
  TEST_CHECK(out == 77);

  std::uint64_t field_state = 0;
  TEST_OK(service.state("field", field_state));
  TEST_OK(service.restore_state("field", 100));
  TEST_OK(service.next_u64("field", out));
  TEST_CHECK(out == 0x23259B94F13CF544ULL);
  TEST_OK(service.state("field", field_state));
  TEST_CHECK(field_state != 100u);

  std::uint64_t battle_state = 0;
  TEST_OK(service.state("battle", battle_state));
  TEST_CHECK(battle_state != 200u);

  const std::vector<RngStreamSnapshot> snapshot = service.capture();
  TEST_CHECK(snapshot.size() == 2);
  TEST_CHECK(snapshot[0].name == "battle");
  TEST_CHECK(snapshot[1].name == "field");
  TEST_OK(service.validate_snapshot(snapshot));
  TEST_OK(service.restore(snapshot));

  std::vector<RngStreamSnapshot> tampered = snapshot;
  tampered[1].seed ^= 1u;
  TEST_ERROR(service.validate_snapshot(tampered), ErrorCategory::validation, "rng.snapshot_mismatch");
  TEST_ERROR(service.restore(tampered), ErrorCategory::validation, "rng.snapshot_mismatch");

  TEST_OK(service.restore_state("battle", 200));
  TEST_OK(service.restore(snapshot));
  TEST_OK(service.next_u64("battle", out));
  TEST_CHECK(out == 0xA765439124F7D3D9ULL);

  // Separately owned streams initialized with identical seeds produce
  // identical sequences; separate ownership is not statistical independence.
  RngService identical_seeds;
  TEST_OK(identical_seeds.add_stream("stream-a", 424242));
  TEST_OK(identical_seeds.add_stream("stream-b", 424242));
  for (int draw = 0; draw < 4; ++draw)
  {
    std::uint64_t value_a = 0;
    std::uint64_t value_b = 0;
    TEST_OK(identical_seeds.next_u64("stream-a", value_a));
    TEST_OK(identical_seeds.next_u64("stream-b", value_b));
    TEST_CHECK(value_a == value_b);
  }
  std::uint64_t bounded_a = 0;
  std::uint64_t bounded_b = 0;
  TEST_OK(identical_seeds.next_bounded("stream-a", 10, bounded_a));
  TEST_OK(identical_seeds.next_bounded("stream-b", 10, bounded_b));
  TEST_CHECK(bounded_a == bounded_b);
  return true;
}

} // namespace

int main()
{
  if (!test_fixed_width())
    return 1;
  if (!test_random_stream())
    return 2;
  if (!test_rng_service())
    return 3;
  return 0;
}
