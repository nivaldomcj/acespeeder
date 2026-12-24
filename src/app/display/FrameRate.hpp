#pragma once

#include <cstdint>
#include <deque>
#include <optional>

namespace ace::app {

  // How many pictures the screen got in the last second, and how evenly.
  class FrameRate {
  public:
    struct Pace {
      // Pictures in the last second.
      int rate = 0;
      // The longest wait for one of them, in milliseconds: a stutter shows
      // here when the rate hardly tells.
      double slowest = 0.0;

      bool operator==(const Pace&) const = default;
    };

    // Call once for each picture the screen gets, with the time in
    // nanoseconds.
    void Count(std::uint64_t now);

    // Counts anew: the time since the last picture was no game time.
    void Restart();

    // Changes twice a second, so that it can be read. None in the first half
    // second.
    [[nodiscard]] std::optional<Pace> Shown() const;

  private:
    // Of the pictures in the last second, and of the last one before it.
    std::deque<std::uint64_t> times;
    std::uint64_t changed = 0;
    std::optional<Pace> shown;
  };

}  // namespace ace::app
