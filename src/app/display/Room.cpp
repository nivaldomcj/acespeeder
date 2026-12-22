#include "app/display/Room.hpp"

#include <algorithm>
#include <utility>

namespace ace::app {

  namespace {

    bool IsBetween(const render::Rectangle& button, float top, float bottom) {
      return button.top < bottom && button.bottom > top;
    }

    // Else it is on the right one.
    bool IsOnLeftHalf(const render::Rectangle& button) {
      return button.left + button.right < render::SCREEN_WIDTH;
    }

  }  // namespace

  Room::Room(float left, float right, std::vector<render::Rectangle> buttons)
      : left(left), right(right), buttons(std::move(buttons)) {}

  float Room::Left(float top, float bottom) const {
    float place = left;
    for (const render::Rectangle& button : buttons) {
      if (IsOnLeftHalf(button) && IsBetween(button, top, bottom)) {
        place = std::max(place, button.right);
      }
    }
    return place;
  }

  float Room::Right(float top, float bottom) const {
    float place = right;
    for (const render::Rectangle& button : buttons) {
      if (!IsOnLeftHalf(button) && IsBetween(button, top, bottom)) {
        place = std::min(place, button.left);
      }
    }
    return place;
  }

}  // namespace ace::app
