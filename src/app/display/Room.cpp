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

    bool Covers(const render::Rectangle& button,
                const render::Rectangle& place) {
      return IsBetween(button, place.top, place.bottom) &&
             button.left < place.right && button.right > place.left;
    }

    render::Rectangle Moved(render::Rectangle place, float across) {
      place.left += across;
      place.right += across;
      return place;
    }

  }  // namespace

  Room::Room(float left, float right, std::vector<render::Rectangle> buttons)
      : left(left), right(right), buttons(std::move(buttons)) {}

  Room Room::Without(const render::Rectangle& taken) const {
    Room rest = *this;
    rest.buttons.push_back(taken);
    return rest;
  }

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

  bool Room::IsFree(const render::Rectangle& place) const {
    return std::ranges::none_of(
        buttons, [&](const auto& button) { return Covers(button, place); });
  }

  render::Rectangle Room::AtLeft(const render::Rectangle& place) const {
    const render::Rectangle beside =
        Moved(place, Left(place.top, place.bottom));
    return IsFree(beside) ? beside : Above(Moved(place, left));
  }

  render::Rectangle Room::AtRight(const render::Rectangle& place) const {
    const auto moved = [&](float edge) {
      return Moved(place, edge - render::SCREEN_WIDTH);
    };
    const render::Rectangle beside = moved(Right(place.top, place.bottom));
    return IsFree(beside) ? beside : Above(moved(right));
  }

  render::Rectangle Room::Above(render::Rectangle place) const {
    const float height = place.bottom - place.top;
    // Above one of them after the other: each time it goes higher.
    for (;;) {
      const auto over = std::ranges::find_if(
          buttons, [&](const auto& button) { return Covers(button, place); });
      if (over == buttons.end()) {
        return place;
      }
      place.bottom = over->top;
      place.top = place.bottom - height;
    }
  }

}  // namespace ace::app
