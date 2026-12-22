#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace ace::tests {

  // What comes out is made of what goes in now, went in the last two times
  // and came out then.
  struct LoudnessFilter {
    double in0 = 0.0;
    double in1 = 0.0;
    double in2 = 0.0;
    double out1 = 0.0;
    double out2 = 0.0;
    double lastIn = 0.0;
    double secondLastIn = 0.0;
    double lastOut = 0.0;
    double secondLastOut = 0.0;

    double Pass(double sample) {
      const double result = in0 * sample + in1 * lastIn + in2 * secondLastIn -
                            out1 * lastOut - out2 * secondLastOut;
      secondLastIn = lastIn;
      lastIn = sample;
      secondLastOut = lastOut;
      lastOut = result;
      return result;
    }
  };

  // How loud sound is to an ear, which hears deep notes less and high ones
  // more: weighed as ITU-R BS.1770 says, for 48,000 samples a second. Silence
  // counts as sound, unlike there: what is compared here has the same notes
  // at the same times.
  class LoudnessMeter {
  public:
    // The samples take turns, left and right.
    void Add(std::span<const float> stereo) {
      std::size_t side = 0;
      for (const double sample : stereo) {
        const double weighed = deep.at(side).Pass(high.at(side).Pass(sample));
        sum += weighed * weighed;
        side = 1 - side;
      }
      count += stereo.size() / 2;
    }

    // In decibels: twice the power is 3 more.
    [[nodiscard]] double Level() const {
      constexpr double LEAST = 1.0e-14;
      const double power = count > 0 ? sum / static_cast<double>(count) : 0.0;
      return 10.0 * std::log10(std::max(power, LEAST));
    }

  private:
    static constexpr LoudnessFilter HIGH{
        .in0 = 1.53512485958697,
        .in1 = -2.69169618940638,
        .in2 = 1.19839281085285,
        .out1 = -1.69065929318241,
        .out2 = 0.73248077421585,
    };
    static constexpr LoudnessFilter DEEP{
        .in0 = 1.0,
        .in1 = -2.0,
        .in2 = 1.0,
        .out1 = -1.99004745483398,
        .out2 = 0.99007225036621,
    };

    std::array<LoudnessFilter, 2> high{HIGH, HIGH};
    std::array<LoudnessFilter, 2> deep{DEEP, DEEP};
    double sum = 0.0;
    std::size_t count = 0;
  };

}  // namespace ace::tests
