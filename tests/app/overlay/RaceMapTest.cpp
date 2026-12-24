#include "app/display/PictureFrame.hpp"
#include "app/overlay/CourseMap.hpp"
#include "app/overlay/RaceMap.hpp"
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"
#include "render/text/Font.hpp"
#include "render/text/TekturFont.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_all.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

using ace::app::CourseMap;
using ace::app::Point;
using ace::app::RaceMap;
using ace::app::RaceMapOf;
using ace::app::Room;
using ace::game::Control;
using ace::game::Course;
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::render::Rectangle;
using ace::tests::Race;
using Phase = ace::game::RaceScreen::Phase;

namespace {

  std::optional<RaceMap> MapOf(const Race& race,
                               RaceMode mode = RaceMode::RACING,
                               const Room& room = {}, float part = 1.0f) {
    return RaceMapOf(race.Screen(), mode, CourseMap(race.TheCourse()), part,
                     room);
  }

  // Of a race that is on its way.
  Rectangle PlaceOf(RaceMode mode, const Room& room = {}) {
    Race race(ace::tests::StraightCourse());
    race.FlyBy();
    race.Hold({}, 60);
    const auto shown = MapOf(race, mode, room);
    REQUIRE(shown.has_value());
    return shown.value_or(RaceMap{}).place;
  }

}  // namespace

TEST_CASE("the map shows while a race is driven, and not in its pause") {
  Race race(ace::tests::StraightCourse());
  race.Tick();
  REQUIRE(race.Screen().CurrentPhase() == Phase::FLY_BY);
  // The best times of the course stand there.
  CHECK(!MapOf(race));
  race.FlyBy();
  CHECK(MapOf(race).has_value());
  race.Hold({}, 60);
  CHECK(MapOf(race).has_value());
  race.Hold({Control::BACK}, 2);
  REQUIRE(race.Screen().CurrentPhase() == Phase::PAUSE);
  // As the rest of the race's display.
  CHECK(!MapOf(race));
  race.Hold({}, 30);
  CHECK(!MapOf(race));
  race.Hold({Control::BACK}, 2);
  REQUIRE(race.Screen().CurrentPhase() == Phase::RACE);
  CHECK(MapOf(race).has_value());

  Race finished(ace::tests::StraightCourse());
  finished.DriveToTheEnd();
  REQUIRE(finished.Screen().CurrentPhase() == Phase::RESULTS);
  CHECK(!MapOf(finished));

  Course course = ace::tests::StraightCourse();
  course.laps = 100;
  course.baseTime = 1.0;
  Race failed(course);
  failed.FlyBy();
  failed.Through(Phase::RACE);
  REQUIRE(failed.Screen().CurrentPhase() == Phase::FAILURE);
  CHECK(!MapOf(failed));
}

TEST_CASE("a replay has the map too") {
  const Course course = ace::tests::StraightCourse();
  Race race(course, {.mode = RaceMode::REPLAY}, 1,
            ace::tests::DrivenOn(course, 1));
  race.FlyBy();
  race.Hold({}, 60);
  CHECK(MapOf(race, RaceMode::REPLAY).has_value());
  race.Hold({Control::BACK}, 2);
  REQUIRE(race.Screen().CurrentPhase() == Phase::PAUSE);
  CHECK(!MapOf(race, RaceMode::REPLAY));
}

TEST_CASE("the map stands at the bottom right, clear of what is there") {
  const Rectangle place = PlaceOf(RaceMode::RACING);
  CHECK(place.right == 620.0f);
  CHECK(place.right - place.left == RaceMap::SIDE);
  CHECK(place.bottom - place.top == RaceMap::SIDE);
  // The time of the last lap ends at 364; the machines left, which a push
  // button can bring next to the map, start at 450.
  CHECK(place.top > 364.0f);
  CHECK(place.bottom < 450.0f);
  // A replay's label starts at 420.
  const Rectangle inReplay = PlaceOf(RaceMode::REPLAY);
  CHECK(inReplay.bottom < 420.0f);
  CHECK(inReplay.right == place.right);
  CHECK(inReplay.bottom - inReplay.top == RaceMap::SIDE);
}

TEST_CASE("a replay's map leaves room for the time of the last lap") {
  // It is as high up there. A lap of more than 100 seconds, in the game's
  // letters: 12 large, in the middle of 470 and slanted to the right.
  constexpr float CELL = 24.0f;
  constexpr float SLANT = 6.0f;
  const ace::render::Font font = ace::render::LoadTekturFont();
  float width = 0.0f;
  for (const char letter : std::string_view("Lap 199.99")) {
    width += font.Advance(letter, CELL);
  }
  CHECK(470.0f + width / 2.0f + SLANT < PlaceOf(RaceMode::REPLAY).left);
}

TEST_CASE("the map goes along with the side of the room") {
  const RaceMode mode = GENERATE(RaceMode::RACING, RaceMode::REPLAY);
  const Rectangle place = PlaceOf(mode);
  const Rectangle wide = PlaceOf(mode, {-100.0f, 740.0f});
  CHECK(wide.right == place.right + 100.0f);
  CHECK(wide.left == place.left + 100.0f);
  CHECK(wide.top == place.top);
  // Beside a button that reaches into its height.
  constexpr Rectangle BUTTON{
      .left = 500.0f,
      .top = 410.0f,
      .right = 600.0f,
      .bottom = 470.0f,
  };
  CHECK(PlaceOf(mode, {0.0f, 640.0f, {BUTTON}}).right == 480.0f);
}

TEST_CASE("every machine is on the map where it is on the course") {
  Race race(ace::tests::WideRing());
  race.FlyBy();
  race.Hold({Control::BUTTON}, 30);
  const CourseMap map(race.TheCourse());
  for (const float part : {0.0f, 0.5f, 1.0f}) {
    const RaceMap shown =
        MapOf(race, RaceMode::RACING, {}, part).value_or(RaceMap{});
    for (int car = 0; car < ace::game::CARS; ++car) {
      CAPTURE(part, car);
      CHECK(shown.machines.at(static_cast<std::size_t>(car)) ==
            map.At(race.Screen().PictureOf(car, part).machine.position));
    }
  }
  // They move between two ticks, and none is where another one is.
  const auto player = [&](float part) {
    return MapOf(race, RaceMode::RACING, {}, part)
        .value_or(RaceMap{})
        .machines.front();
  };
  CHECK(player(0.0f) != player(0.5f));
  CHECK(player(0.5f) != player(1.0f));
  const RaceMap now = MapOf(race).value_or(RaceMap{});
  CHECK(now.machines.at(1) != now.machines.at(0));
  CHECK(now.machines.at(7) != now.machines.at(1));
}
