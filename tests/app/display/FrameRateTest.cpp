#include "app/display/FrameRate.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_all.hpp>

#include <cmath>
#include <cstdint>

using ace::app::FrameRate;

namespace {

  constexpr double SECOND = 1.0e9;

  // Pictures that come evenly, counted on from any time.
  struct Pictures {
    FrameRate rate;
    double now = 5.0e9;

    void Run(double seconds, double each) {
      const double end = now + seconds * SECOND;
      while (now + SECOND / each <= end) {
        now += SECOND / each;
        rate.Count(static_cast<std::uint64_t>(now));
      }
    }

    // 0 for none yet.
    [[nodiscard]] int Rate() const {
      return rate.Shown().value_or(FrameRate::Pace{}).rate;
    }

    // In milliseconds.
    [[nodiscard]] double Slowest() const {
      return rate.Shown().value_or(FrameRate::Pace{}).slowest;
    }
  };

}  // namespace

TEST_CASE("the frame rate is the number of pictures in a second") {
  const double each = GENERATE(1.0, 30.0, 59.94, 60.0, 120.0, 165.0, 1000.0);
  CAPTURE(each);
  Pictures pictures;
  pictures.Run(3.0, each);
  CHECK(pictures.Rate() == std::lround(each));
}

TEST_CASE("the first frame rate comes after half a second") {
  Pictures pictures;
  CHECK_FALSE(pictures.rate.Shown().has_value());
  pictures.Run(0.45, 60.0);
  CHECK_FALSE(pictures.rate.Shown().has_value());
  pictures.Run(0.1, 60.0);
  CHECK(pictures.Rate() == 60);
}

TEST_CASE("pictures that are missing count as missing for a second") {
  Pictures pictures;
  pictures.Run(2.0, 60.0);
  // Nothing for three quarters of a second.
  pictures.now += 0.75 * SECOND;
  pictures.Run(0.02, 60.0);
  const int late = pictures.Rate();
  CHECK(late >= 14);
  CHECK(late <= 17);
  pictures.Run(1.6, 60.0);
  CHECK(pictures.Rate() == 60);
}

TEST_CASE("the frame rate changes twice a second and no more") {
  Pictures pictures;
  pictures.Run(1.0, 60.0);
  int changes = 0;
  int last = pictures.Rate();
  // Every picture comes a little later than the one before.
  for (int i = 0; i < 300; ++i) {
    const double each = 60.0 - 0.1 * i;
    pictures.now += SECOND / each;
    pictures.rate.Count(static_cast<std::uint64_t>(pictures.now));
    if (pictures.Rate() != last) {
      last = pictures.Rate();
      ++changes;
    }
  }
  // 300 pictures take about seven seconds.
  CHECK(changes >= 10);
  CHECK(changes <= 14);
}

TEST_CASE("a pause isn't counted, and the number stays until the next") {
  Pictures pictures;
  pictures.Run(2.0, 120.0);
  pictures.now += 60.0 * SECOND;
  pictures.rate.Restart();
  CHECK(pictures.Rate() == 120);
  pictures.Run(0.4, 60.0);
  CHECK(pictures.Rate() == 120);
  pictures.Run(0.2, 60.0);
  CHECK(pictures.Rate() == 60);
}

TEST_CASE("the slowest picture of the last second tells of a stutter") {
  const double each = GENERATE(30.0, 60.0, 120.0);
  CAPTURE(each);
  Pictures pictures;
  pictures.Run(3.0, each);
  const double usual = 1000.0 / each;
  CHECK(std::abs(pictures.Slowest() - usual) < 0.01);
  // One that takes 88.2 ms.
  pictures.now += 0.0882 * SECOND;
  pictures.rate.Count(static_cast<std::uint64_t>(pictures.now));
  pictures.Run(0.6, each);
  CHECK(std::abs(pictures.Slowest() - 88.2) < 0.01);
  // For a second, and until the numbers change again.
  pictures.Run(1.1, each);
  CHECK(std::abs(pictures.Slowest() - usual) < 0.01);
}

TEST_CASE("a pause is no slow picture") {
  Pictures pictures;
  pictures.Run(2.0, 60.0);
  pictures.now += 5.0 * SECOND;
  pictures.rate.Restart();
  pictures.Run(1.0, 60.0);
  CHECK(pictures.Slowest() < 17.0);
}
