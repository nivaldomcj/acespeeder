#include "game/base/Controls.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::game::Control;
using ace::game::Controls;

TEST_CASE("a fresh press is told apart from a held control") {
  Controls controls;
  CHECK_FALSE(controls.IsHeld(Control::LEFT));
  controls.Advance({Control::LEFT});
  CHECK(controls.IsHeld(Control::LEFT));
  CHECK(controls.IsPressed(Control::LEFT));
  CHECK_FALSE(controls.IsHeld(Control::RIGHT));
  controls.Advance({Control::LEFT, Control::BUTTON});
  CHECK(controls.IsHeld(Control::LEFT));
  CHECK_FALSE(controls.IsPressed(Control::LEFT));
  CHECK(controls.IsPressed(Control::BUTTON));
  controls.Advance({});
  CHECK_FALSE(controls.IsHeld(Control::LEFT));
  controls.Advance({Control::LEFT});
  CHECK(controls.IsPressed(Control::LEFT));
}
