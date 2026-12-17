#include "game/CameraBehind.hpp"

#include "math/Orientation.hpp"
#include "math/Trigonometry.hpp"

#include <array>
#include <cstddef>
#include <iterator>

namespace ace::game {

  namespace {

    // The race's camera at rest (docs/original.md, Feel): how far it is
    // from the car, and how far down it looks, in radians.
    struct View {
      Control control = Control::VIEW_1;
      float distance = 0.0f;
      float pitch = 0.0f;
    };
    constexpr std::array VIEWS{
        View{.control = Control::VIEW_1, .distance = 75.0f, .pitch = 0.419f},
        View{.control = Control::VIEW_2, .distance = 100.0f, .pitch = 0.488f},
        View{.control = Control::VIEW_3, .distance = 150.0f, .pitch = 0.454f},
        View{.control = Control::VIEW_4, .distance = 300.0f, .pitch = 0.523f},
    };

    const View& ViewAt(int index) {
      return VIEWS.at(static_cast<std::size_t>(index));
    }

    math::Pose PlaceFor(const math::Pose& machine, const View& view) {
      const auto up = static_cast<float>(math::Sin(view.pitch));
      const auto back = static_cast<float>(math::Cos(view.pitch));
      return {
          .position = machine.position +
                      view.distance * (up * machine.orientation.up -
                                       back * machine.orientation.forward),
          .orientation = math::AroundX(view.pitch) * machine.orientation,
      };
    }

  }  // namespace

  CameraBehind::CameraBehind(const math::Pose& machine)
      : place(PlaceFor(machine, ViewAt(view))) {}

  void CameraBehind::Advance(const math::Pose& machine,
                             const Controls& controls, bool hasJumped) {
    int newView = view;
    for (int i = 0; i < std::ssize(VIEWS); ++i) {
      if (controls.IsPressed(ViewAt(i).control)) {
        newView = i;
      }
    }
    const math::Pose next = PlaceFor(machine, ViewAt(newView));
    if (hasJumped || newView != view) {
      place.JumpTo(next);
    } else {
      place.MoveTo(next);
    }
    view = newView;
  }

  void CameraBehind::Stay() {
    place.MoveTo(place.Now());
  }

  const Motion& CameraBehind::Place() const {
    return place;
  }

  void CameraBehind::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(view);
    place.AddTo(fingerprint);
  }

}  // namespace ace::game
