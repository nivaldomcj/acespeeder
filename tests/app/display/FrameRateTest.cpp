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
  };

}  // namespace

TEST_CASE("the frame rate is the number of pictures in a second") {
  const double each = GENERATE(1.0, 30.0, 59.94, 60.0, 120.0, 165.0, 1000.0);
  CAPTURE(each);
  Pictures pictures;
  pictures.Run(3.0, each);
  CHECK(pictures.rate.Shown() == std::lround(each));
}

TEST_CASE("the first frame rate comes after half a second") {
  Pictures pictures;
  CHECK_FALSE(pictures.rate.Shown().has_value());
  pictures.Run(0.45, 60.0);
  CHECK_FALSE(pictures.rate.Shown().has_value());
  pictures.Run(0.1, 60.0);
  CHECK(pictures.rate.Shown() == 60);
}

TEST_CASE("pictures that are missing count as missing for a second") {
  Pictures pictures;
  pictures.Run(2.0, 60.0);
  // Nothing for three quarters of a second.
  pictures.now += 0.75 * SECOND;
  pictures.Run(0.02, 60.0);
  const int late = pictures.rate.Shown().value_or(0);
  CHECK(late >= 14);
  CHECK(late <= 17);
  pictures.Run(1.6, 60.0);
  CHECK(pictures.rate.Shown() == 60);
}

TEST_CASE("the frame rate changes twice a second and no more") {
  Pictures pictures;
  pictures.Run(1.0, 60.0);
  int changes = 0;
  std::optional<int> last = pictures.rate.Shown();
  // Every picture comes a little later than the one before.
  for (int i = 0; i < 300; ++i) {
    const double each = 60.0 - 0.1 * i;
    pictures.now += SECOND / each;
    pictures.rate.Count(static_cast<std::uint64_t>(pictures.now));
    if (pictures.rate.Shown() != last) {
      last = pictures.rate.Shown();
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
  CHECK(pictures.rate.Shown() == 120);
  pictures.Run(0.4, 60.0);
  CHECK(pictures.rate.Shown() == 120);
  pictures.Run(0.2, 60.0);
  CHECK(pictures.rate.Shown() == 60);
}
