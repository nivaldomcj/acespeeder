#pragma once

#include <memory>

namespace ace::platform {

  // Whether the player has left the screen: it is locked, dark or asleep.
  // Only Windows needs it, where SDL doesn't say so and a program plays on:
  // even asleep, as many laptops only turn their screen off. Elsewhere the
  // screen is never left; SDL says there when the window can't be seen.
  class ScreenWatch {
  public:
    // On the thread that handles SDL's events, which brings Windows' news.
    ScreenWatch();
    ~ScreenWatch();
    ScreenWatch(const ScreenWatch&) = delete;
    ScreenWatch& operator=(const ScreenWatch&) = delete;
    ScreenWatch(ScreenWatch&&) = delete;
    ScreenWatch& operator=(ScreenWatch&&) = delete;

    [[nodiscard]] bool IsLeft() const;

    // Whether the player has left it since the last call, also when they are
    // back already: a laptop can sleep and wake between two pictures.
    bool TakeLeaving();

  private:
    struct Signals;
    // None where there is nothing to watch.
    std::unique_ptr<Signals> signals;
  };

}  // namespace ace::platform
