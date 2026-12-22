#include "game/MadeCourse.hpp"
#include "game/screens/CourseDemoScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>

using ace::game::Control;
using ace::game::Controls;
using ace::game::Course;
using ace::game::CourseDemoScreen;
using ace::game::PropKind;
using Part = ace::game::CourseDemoScreen::Part;

namespace {

  // How long the flight over the open ground lasts.
  constexpr int FLIGHT = 911;

  // A demo on WideRing that goes on one tick at a time.
  class Watched {
  public:
    bool Tick(const ace::game::ControlSet& held = {}) {
      controls.Advance(held);
      return demo.Advance(course, controls);
    }

    void Wait(int ticks) {
      for (int i = 0; i < ticks; ++i) {
        REQUIRE(!Tick());
      }
    }

    [[nodiscard]] const CourseDemoScreen& Demo() const {
      return demo;
    }

  private:
    Course course = ace::tests::WideRing();
    CourseDemoScreen demo{course};
    Controls controls;
  };

}  // namespace

TEST_CASE("the course demo's car drives itself round the course") {
  Watched watched;
  const CourseDemoScreen& demo = watched.Demo();
  const auto place = [&demo] {
    return demo.PlayersCar().State().pose.position;
  };
  const auto start = place();
  // It waits while the camera flies in.
  watched.Wait(FLIGHT);
  CHECK(place() == start);
  CHECK(demo.CurrentPart() == Part::DRIVE);
  int laps = 0;
  int lastLap = demo.PlayersCar().State().lap;
  // Left alone, and with a key that only makes it lean.
  for (int tick = 0; tick < 700; ++tick) {
    REQUIRE(!watched.Tick(tick < 300 ? ace::game::ControlSet{}
                                     : ace::game::ControlSet{Control::LEFT}));
    REQUIRE(demo.PlayersCar().State().isOnCourse);
    laps += demo.PlayersCar().State().lap > lastLap ? 1 : 0;
    lastLap = demo.PlayersCar().State().lap;
  }
  CHECK(laps >= 1);
  CHECK(demo.PlayersCar().State().drivesItself);
  CHECK(demo.PlayersCar().State().steering < 0.0f);
  CHECK(Length(place() - start) > 100.0f);
  // The camera follows it.
  CHECK(Length(demo.Camera().Now().position - place()) < 400.0f);
}

TEST_CASE("the demo's sign turns, alone in a tunnel in the end") {
  Watched watched;
  const CourseDemoScreen& demo = watched.Demo();
  const auto kinds = [&demo] {
    std::set<PropKind> found;
    for (const ace::game::Prop& prop : demo.Models().Now()) {
      found.insert(prop.kind);
    }
    return found;
  };
  watched.Wait(FLIGHT + 700);
  CHECK(kinds().empty());
  watched.Wait(100);
  CHECK(demo.CurrentPart() == Part::SIGN);
  CHECK(kinds() == std::set{PropKind::START_SIGN});
  watched.Wait(150);
  CHECK(demo.CurrentPart() == Part::TUNNEL);
  CHECK(kinds() == std::set{PropKind::START_SIGN, PropKind::TUNNEL});
  // Here the button does nothing.
  REQUIRE(!watched.Tick({Control::BUTTON}));
  CHECK(demo.CurrentPart() == Part::TUNNEL);
}

TEST_CASE("the demo's camera cuts from one part to another") {
  Watched watched;
  const CourseDemoScreen& demo = watched.Demo();
  // Between two ticks it is where it goes to, not on the way.
  const auto cuts = [&demo] {
    return demo.Camera().At(0.5f) == demo.Camera().Now();
  };
  watched.Wait(10);
  CHECK(!cuts());
  watched.Wait(FLIGHT - 9);
  CHECK(demo.CurrentPart() == Part::DRIVE);
  CHECK(cuts());
  watched.Wait(1);
  CHECK(!cuts());
  // Into the close it goes on as it was.
  REQUIRE(!watched.Tick({Control::BUTTON}));
  CHECK(demo.CurrentPart() == Part::CLOSING);
  CHECK(!cuts());
  CHECK(demo.DoorsAhead().AreShown());
}

TEST_CASE("the demo's picture stays whole as one part leads to the next") {
  Watched watched;
  const CourseDemoScreen& demo = watched.Demo();
  const auto shows = [&demo](PropKind kind) {
    return std::ranges::any_of(
        demo.Models().Now(),
        [kind](const ace::game::Prop& prop) { return prop.kind == kind; });
  };
  int changes = 0;
  while (true) {
    const auto before = demo.Camera().Now();
    const bool isOver = watched.Tick();
    if (demo.ShownPart() != demo.CurrentPart()) {
      ++changes;
      CHECK(demo.Camera().Now() == before);
    }
    // The tunnel is there from the first moment without the course.
    REQUIRE(shows(PropKind::TUNNEL) == (demo.ShownPart() == Part::TUNNEL));
    if (isOver) {
      break;
    }
  }
  // Into the drive, to the sign and into the tunnel.
  CHECK(changes == 3);
}
