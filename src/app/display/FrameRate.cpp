#include "app/display/FrameRate.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ace::app {

  void FrameRate::Count(std::uint64_t now) {
    constexpr std::uint64_t SECOND = 1'000'000'000;
    if (times.empty()) {
      changed = now;
    }
    times.push_back(now);
    while (times.size() > 2 && now - times.at(1) >= SECOND) {
      times.pop_front();
    }
    if (now - changed < SECOND / 2) {
      return;
    }
    changed = now;
    // The way to the first picture in this second may have begun before it:
    // only its part in it counts. So an even rate doesn't jump by one.
    const std::uint64_t whole = now - times.front();
    const std::uint64_t taken = std::min(whole, SECOND);
    const auto firstWay = static_cast<double>(times.at(1) - times.front());
    const double firstPart =
        (firstWay - static_cast<double>(whole - taken)) / firstWay;
    const double pictures = static_cast<double>(times.size() - 2) + firstPart;
    std::uint64_t slowest = 0;
    for (std::size_t i = 1; i < times.size(); ++i) {
      slowest = std::max(slowest, times.at(i) - times.at(i - 1));
    }
    constexpr double MILLISECOND = 1.0e6;
    shown = {
        .rate = static_cast<int>(
            std::lround(pictures * static_cast<double>(SECOND) /
                        static_cast<double>(taken))),
        .slowest = static_cast<double>(slowest) / MILLISECOND,
    };
  }

  void FrameRate::Restart() {
    times.clear();
  }

  std::optional<FrameRate::Pace> FrameRate::Shown() const {
    return shown;
  }

}  // namespace ace::app
