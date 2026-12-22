#include "math/numbers/Trigonometry.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>

using ace::math::Cos;
using ace::math::Sin;

namespace {

  struct Reference {
    double angle = 0.0;
    double sin = 0.0;
    double cos = 0.0;
  };

  // Worked out with 200-bit arithmetic (mpmath) and rounded to double.
  constexpr std::array<Reference, 16> REFERENCES{
      {
          {.angle = 0.0, .sin = 0x0.0p+0, .cos = 0x1.0p+0},
          {.angle = -0.0, .sin = 0x0.0p+0, .cos = 0x1.0p+0},
          {
              .angle = 0x1.12e0be826d695p-30,
              .sin = 0x1.12e0be826d695p-30,
              .cos = 0x1.0p+0,
          },
          {
              .angle = 0x1.0p-1,
              .sin = 0x1.eaee8744b05f0p-2,
              .cos = 0x1.c1528065b7d50p-1,
          },
          {
              .angle = 0x1.921fb54442d18p-1,
              .sin = 0x1.6a09e667f3bccp-1,
              .cos = 0x1.6a09e667f3bcdp-1,
          },
          {
              .angle = 0x1.0p+0,
              .sin = 0x1.aed548f090ceep-1,
              .cos = 0x1.14a280fb5068cp-1,
          },
          {
              .angle = 0x1.921fb54442d18p+0,
              .sin = 0x1.0p+0,
              .cos = 0x1.1a62633145c07p-54,
          },
          {
              .angle = -0x1.0p+1,
              .sin = -0x1.d18f6ead1b446p-1,
              .cos = -0x1.aa22657537205p-2,
          },
          {
              .angle = 0x1.91eb851eb851fp+1,
              .sin = 0x1.a18120c2c1274p-10,
              .cos = -0x1.ffffd5719f5d7p-1,
          },
          {
              .angle = std::numbers::pi,
              .sin = 0x1.1a62633145c07p-53,
              .cos = -0x1.0p+0,
          },
          {
              .angle = 0x1.921fb54442d18p+2,
              .sin = -0x1.1a62633145c07p-52,
              .cos = 0x1.0p+0,
          },
          {
              .angle = 0x1.6p+4,
              .sin = -0x1.220a29f6eb9f4p-7,
              .cos = -0x1.fffadd8d4acdap-1,
          },
          {
              .angle = 0x1.63p+8,
              .sin = -0x1.f9bd0307d1de3p-16,
              .cos = -0x1.fffffffc18e4cp-1,
          },
          {
              .angle = -0x1.f420000000000p+9,
              .sin = -0x1.e1702343c0531p-1,
              .cos = 0x1.5c7d948a31cf2p-2,
          },
          {
              .angle = 0x1.e240c9fbe76c9p+16,
              .sin = -0x1.ff50e60ab53f9p-1,
              .cos = 0x1.a74d27c41b22ap-5,
          },
          {
              .angle = 0x1.e848000000000p+19,
              .sin = -0x1.6664b2568d867p-2,
              .cos = 0x1.df9df9906d32cp-1,
          },
      },
  };

  bool Near(double value, double expected) {
    const double step =
        std::nextafter(std::fabs(expected),
                       std::numeric_limits<double>::infinity()) -
        std::fabs(expected);
    return std::fabs(value - expected) <= step;
  }

}  // namespace

TEST_CASE("sine and cosine are within one unit in the last place") {
  for (const Reference& reference : REFERENCES) {
    CAPTURE(reference.angle);
    CHECK(Near(Sin(reference.angle), reference.sin));
    CHECK(Near(Cos(reference.angle), reference.cos));
  }
  CHECK(std::isnan(Sin(std::numeric_limits<double>::infinity())));
  CHECK(std::isnan(Cos(std::numeric_limits<double>::quiet_NaN())));
}

// The hash was made on macOS (arm64) and is the same on x86_64. A platform
// or a change that gives other bits would break replays between machines.
TEST_CASE("sine and cosine give the same bits on every platform") {
  std::uint64_t random = 1;
  std::uint64_t hash = 0xCBF29CE484222325U;  // FNV-1a
  const auto add = [&hash](double value) {
    hash = (hash ^ std::bit_cast<std::uint64_t>(value)) * 0x100000001B3U;
  };
  for (int i = 0; i < 100'000; ++i) {
    random ^= random << 13U;
    random ^= random >> 7U;
    random ^= random << 17U;
    const double angle =
        static_cast<double>(random >> 11U) * 0x1p-53 * 2000.0 - 1000.0;
    add(Sin(angle));
    add(Cos(angle));
  }
  CHECK(hash == 0x2893323B1BA44115U);
}
