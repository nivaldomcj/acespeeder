#pragma once

#include <memory>

namespace ace::platform {

  // Whether the player has left the screen: it is locked, dark or asleep.
  // Windows and Linux need it. On Windows SDL doesn't say so, and a program
  // plays on: even asleep, as many laptops only turn their screen off. On
  // Linux SDL says late that the window can't be seen, or not at all.
  // Elsewhere it says so in time, and the screen is never left.
  class ScreenWatch {
  public:
    // On the thread that handles SDL's events, which brings Windows' news.
    ScreenWatch();
    ~ScreenWatch();
    ScreenWatch(const ScreenWatch&) = delete;
    ScreenWatch& operator=(const ScreenWatch&) = delete;
    ScreenWatch(ScreenWatch&&) = delete;
    ScreenWatch& operator=(ScreenWatch&&) = delete;

    // As of the last TakeLeaving.
    [[nodiscard]] bool IsLeft() const;

    // Whether the player has left it since the last call, also when they are
    // back already: a laptop can sleep and wake between two pictures. Reads
    // what Linux has to say.
    bool TakeLeaving();

  private:
    struct Signals;
    // None where there is nothing to watch.
    std::unique_ptr<Signals> signals;
  };

}  // namespace ace::platform
