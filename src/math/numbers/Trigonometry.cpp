#include "math/numbers/Trigonometry.hpp"

#include <array>
#include <cmath>

namespace ace::math {

  namespace {

    // An angle brought into -pi/4 to pi/4 by taking off quarter turns. The
    // value is high + low: one double alone would lose the last bits.
    struct Reduced {
      double high = 0.0;
      double low = 0.0;
      // Quarter turns taken off, 0 to 3 after whole turns.
      int quarter = 0;
    };

    Reduced Reduce(double angle) {
      // pi/2 in three parts. The first two have 33 bits each, so their
      // products with a whole number up to 2^20 are exact.
      constexpr double PART_1 = 0x1.921fb544p+0;
      constexpr double PART_2 = 0x1.0b4611a6p-34;
      constexpr double PART_3 = 0x1.3198a2e037073p-69;
      constexpr double QUARTERS_PER_RADIAN = 0x1.45f306dc9c883p-1;

      const double quarters = std::round(angle * QUARTERS_PER_RADIAN);
      const double first = angle - quarters * PART_1;
      const double second = quarters * PART_2;
      const double difference = first - second;
      // What the subtraction rounded away (Knuth's two-sum).
      const double taken = difference - first;
      const double lost = (first - (difference - taken)) - (second + taken);
      const double tail = lost - quarters * PART_3;

      const double high = difference + tail;
      const double low = (difference - high) + tail;
      const double turned = std::fmod(quarters, 4.0);
      const int quarter =
          static_cast<int>(turned < 0.0 ? turned + 4.0 : turned);
      return {.high = high, .low = low, .quarter = quarter};
    }

    // 1 / n!, the coefficients of both series.
    constexpr double InverseFactorial(int n) {
      double factorial = 1.0;
      for (int i = 2; i <= n; ++i) {
        factorial *= i;
      }
      return 1.0 / factorial;
    }

    // The sum of c[0] + c[1] z + c[2] z^2..., from the smallest term up.
    template <std::size_t N>
    double Polynomial(const std::array<double, N>& coefficients, double z) {
      double sum = 0.0;
      for (auto c = coefficients.rbegin(); c != coefficients.rend(); ++c) {
        sum = sum * z + *c;
      }
      return sum;
    }

    // Both series stop where the next term, at pi/4, is below a tenth of
    // the last bit of the result.
    double SinNearZero(double high, double low) {
      constexpr std::array SERIES{
          -InverseFactorial(3),  InverseFactorial(5),   -InverseFactorial(7),
          InverseFactorial(9),   -InverseFactorial(11), InverseFactorial(13),
          -InverseFactorial(15), InverseFactorial(17),
      };
      const double z = high * high;
      return high + (high * z * Polynomial(SERIES, z) + low * (1.0 - z * 0.5));
    }

    double CosNearZero(double high, double low) {
      constexpr std::array SERIES{
          InverseFactorial(4),   -InverseFactorial(6),  InverseFactorial(8),
          -InverseFactorial(10), InverseFactorial(12),  -InverseFactorial(14),
          InverseFactorial(16),  -InverseFactorial(18),
      };
      const double z = high * high;
      const double half = z * 0.5;
      // 1 - half loses bits; add back what it lost with the small terms.
      const double most = 1.0 - half;
      return most + ((1.0 - most) - half +
                     (z * z * Polynomial(SERIES, z) - high * low));
    }

  }  // namespace

  double Sin(double angle) {
    if (!std::isfinite(angle)) {
      return angle - angle;  // not a number
    }
    const Reduced reduced = Reduce(angle);
    switch (reduced.quarter) {
      case 0:
        return SinNearZero(reduced.high, reduced.low);
      case 1:
        return CosNearZero(reduced.high, reduced.low);
      case 2:
        return -SinNearZero(reduced.high, reduced.low);
      default:
        return -CosNearZero(reduced.high, reduced.low);
    }
  }

  double Cos(double angle) {
    if (!std::isfinite(angle)) {
      return angle - angle;  // not a number
    }
    const Reduced reduced = Reduce(angle);
    switch (reduced.quarter) {
      case 0:
        return CosNearZero(reduced.high, reduced.low);
      case 1:
        return -SinNearZero(reduced.high, reduced.low);
      case 2:
        return -CosNearZero(reduced.high, reduced.low);
      default:
        return SinNearZero(reduced.high, reduced.low);
    }
  }

}  // namespace ace::math
