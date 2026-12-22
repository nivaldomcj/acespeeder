#include "game/MadeCourse.hpp"
#include "game/camera/PlayersCamera.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>

using ace::game::CarState;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::PlayersCamera;
using ace::game::ZoneKind;
using ace::math::Pose;
using Catch::Matchers::WithinAbs;

namespace {

  // A camera behind a car that stands at the world's middle, unless it is
  // moved.
  struct Behind {
    Course course = ace::tests::StraightCourse();
    CarState car;
    PlayersCamera camera{car};
    Controls controls;
    int ticks = 0;

    void Tick(const ControlSet& held = {}) {
      controls.Advance(held);
      camera.Advance(course, car, controls, ticks);
      ++ticks;
    }

    void Wait(int count) {
      for (int i = 0; i < count; ++i) {
        Tick();
      }
    }

    [[nodiscard]] float Distance() const {
      return Length(camera.Place().position - car.pose.position);
    }
  };

}  // namespace

TEST_CASE("the camera looks down at the car from behind, at rest") {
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
  Behind behind;
  behind.Tick({view.control});
  behind.Wait(200);
  const Pose& place = behind.camera.Place();
  CHECK_THAT(place.position.x, WithinAbs(0.0f, 0.1f));
  CHECK_THAT(place.position.y, WithinAbs(view.above, 0.1f));
  CHECK_THAT(place.position.z, WithinAbs(-view.back, 0.1f));
  // It looks at a point 30 above the car and 25 ahead.
  CHECK_THAT(
      place.orientation.forward.y,
      WithinAbs(-std::sin(std::atan2(view.above - 30.0f, view.back + 25.0f)),
                0.001f));
}

TEST_CASE("a race starts at rest in the second view") {
  Behind behind;
  const Pose start = behind.camera.Place();
  behind.Wait(50);
  CHECK(Length(behind.camera.Place().position - start.position) < 0.01f);
  CHECK_THAT(behind.Distance(), WithinAbs(100.0f, 0.01f));
}

TEST_CASE("a new view is reached a tenth of the way at a time") {
  Behind behind;
  behind.Wait(1);
  // It counts from the next tick on.
  behind.Tick({Control::VIEW_4});
  CHECK_THAT(behind.Distance(), WithinAbs(100.0f, 0.01f));
  behind.Tick({Control::VIEW_4});
  CHECK_THAT(behind.Distance(), WithinAbs(120.0f, 0.01f));
  behind.Wait(1);
  CHECK_THAT(behind.Distance(), WithinAbs(138.0f, 0.01f));
  behind.Wait(100);
  CHECK_THAT(behind.Distance(), WithinAbs(300.0f, 0.1f));
}

TEST_CASE("the camera falls back while something throws the car forward") {
  const auto kind = GENERATE(ZoneKind::BOOST, ZoneKind::JUMP, ZoneKind::RAMP);
  Behind behind;
  auto& zone = behind.course.zones.emplace_back();
  zone.kind = kind;
  zone.flight.ticks = 40.0f;
  behind.car.zone = {.isActive = true, .kind = kind, .age = 0};
  float farthest = 0.0f;
  for (int age = 0; age < 24; ++age) {
    behind.car.zone.age = age;
    behind.Tick();
    farthest = std::max(farthest, behind.Distance());
  }
  // At most 1.5 times as far, or 3 times on a ramp, but it takes a while.
  if (kind == ZoneKind::RAMP) {
    CHECK(farthest > 200.0f);
    CHECK(farthest < 300.0f);
  } else {
    CHECK(farthest > 130.0f);
    CHECK(farthest < 150.0f);
  }
  behind.car.zone.isActive = false;
  behind.Wait(100);
  CHECK_THAT(behind.Distance(), WithinAbs(100.0f, 0.1f));
}

TEST_CASE("the camera sways only while the car steers hard") {
  // Full lock is 0.03 to each side, and it sways past 0.025.
  const float steering = GENERATE(0.03f, -0.03f, 0.024f);
  Behind behind;
  behind.car.steering = steering;
  float lowest = 1000.0f;
  float highest = 0.0f;
  for (int i = 0; i < 100; ++i) {
    behind.Tick();
    const float height = behind.camera.Place().position.y;
    lowest = std::min(lowest, height);
    highest = std::max(highest, height);
  }
  if (std::abs(steering) > 0.025f) {
    CHECK(highest - lowest > 0.4f);
    CHECK(highest - lowest < 0.7f);
  } else {
    CHECK(highest - lowest < 0.01f);
  }
}

TEST_CASE("the camera turns after the car, not with it") {
  Behind behind;
  behind.car.pose.orientation = ace::math::AroundY(0.2f);
  behind.Tick();
  const auto turned = [&] {
    const auto& forward = behind.camera.Place().orientation.forward;
    return std::atan2(forward.x, forward.z);
  };
  CHECK(turned() > 0.0f);
  CHECK(turned() < 0.15f);
  behind.Wait(100);
  CHECK_THAT(turned(), WithinAbs(0.2f, 0.001f));
}
