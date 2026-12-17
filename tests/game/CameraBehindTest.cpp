#include "game/CameraBehind.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using ace::game::CameraBehind;
using ace::game::Control;
using ace::game::Controls;
using ace::game::Motion;
using ace::math::Pose;
using Catch::Matchers::WithinAbs;

namespace {

  float LastStep(const Motion& motion) {
    return Length(motion.Now().position - motion.At(0.0f).position);
  }

}  // namespace

TEST_CASE("the camera looks down at the machine from behind, at rest") {
  struct View {
    Control control;
    float above;
    float back;
  };
  // Measured in the original (docs/original.md, Camera).
  const auto view = GENERATE(View{Control::VIEW_1, 30.49f, 68.52f},
                             View{Control::VIEW_2, 46.93f, 88.31f},
                             View{Control::VIEW_3, 65.72f, 134.83f},
                             View{Control::VIEW_4, 149.93f, 259.85f});
  CameraBehind camera(Pose{});
  Controls controls;
  controls.Advance({view.control});
  camera.Advance(Pose{}, controls);
  const Pose& place = camera.Place().Now();
  CHECK_THAT(place.position.y, WithinAbs(view.above, 0.1f));
  CHECK_THAT(place.position.z, WithinAbs(-view.back, 0.1f));
  CHECK_THAT(place.orientation.forward.y,
             WithinAbs(-std::sin(std::atan2(view.above, view.back)), 0.001f));
}

TEST_CASE("a new view takes effect at once") {
  CameraBehind camera(Pose{});
  Controls controls;
  controls.Advance({});
  camera.Advance({.position = {.z = 10.0f}}, controls);
  CHECK(LastStep(camera.Place()) > 9.0f);

  // No picture shows the camera on the way.
  controls.Advance({Control::VIEW_4});
  camera.Advance({.position = {.z = 20.0f}}, controls);
  CHECK(LastStep(camera.Place()) == 0.0f);

  // Held, the key does nothing more.
  controls.Advance({Control::VIEW_4});
  camera.Advance({.position = {.z = 30.0f}}, controls);
  CHECK(LastStep(camera.Place()) > 9.0f);

  // A machine that jumps takes the camera with it.
  camera.Advance({.position = {.z = 500.0f}}, controls, true);
  CHECK(LastStep(camera.Place()) == 0.0f);
  const Pose before = camera.Place().Now();
  camera.Stay();
  CHECK(camera.Place().Now() == before);
  CHECK(LastStep(camera.Place()) == 0.0f);
}
