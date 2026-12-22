#include "game/car/Grid.hpp"

#include "game/car/Walls.hpp"
#include "game/course/Road.hpp"

#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    // How many segments make a lap: the last one only closes the loop.
    int SegmentsOf(const Course& course) {
      return static_cast<int>(course.segments.size()) - 1;
    }

    bool IsGap(const Course& course, int segment) {
      return course.segments.at(static_cast<std::size_t>(segment)).kind ==
             RoadKind::GAP;
    }

    // A car as the original sets up every car, driving itself, then put
    // at a place on the road and on a lap. Original: 0x4048c0.
    Car SelfDriving(const Course& course, const RoadPlace& place, int lap,
                    int machine, float power) {
      return Car(CarState{
          .machine = machine,
          .place = place,
          .pose = PoseOnRoad(course, place),
          .lap = lap,
          .power = power,
          .drivesItself = true,
      });
    }

    RoadPlace MiddleOfRoad(int segment, float along) {
      return {
          .segment = segment,
          .along = along,
          .lane = ROAD_LANE,
          .across = ROAD_MIDDLE - ROAD_LANE,
          .height = DRIVING_HEIGHT,
      };
    }

    // Past the course's end it goes on from its start, a lap further.
    // Stepping out of a gap the original goes back by the number of laps
    // instead of segments, a slip that no course reaches: none ends in a
    // gap.
    void GoRound(const Course& course, RoadPlace& place, int& lap) {
      const int segments = SegmentsOf(course);
      while (place.segment >= segments) {
        place.segment -= segments;
        ++lap;
      }
    }

  }  // namespace

  std::vector<Car> LineUp(const Course& course, float power) {
    constexpr double FIRST = 0.5;
    constexpr double SPREAD = 0.75;
    constexpr double GAP_STEP = 0.2;
    constexpr double NEAR_PLAYER = 0.05;
    constexpr double STEP_BACK = 0.1;
    const int segments = SegmentsOf(course);
    std::vector<Car> cars;
    const RoadPlace start =
        PlaceOnRoad(course.playerStart, ROAD_MIDDLE, DRIVING_HEIGHT);
    cars.push_back(SelfDriving(course, start, 0, SELF_DRIVING_MACHINE, power));

    // The first just ahead of the player, the last 0.75 x (1 - base time /
    // rivals' time) of the whole race ahead, the others evenly between.
    const auto nearest = static_cast<float>(course.playerStart + FIRST);
    const auto farthest =
        static_cast<float>((1.0 - course.baseTime / course.rivalTime) *
                               segments * course.laps * SPREAD +
                           course.playerStart);
    const double playerAt = double{start.along} + start.segment;
    for (int rival = 0; rival < CARS - 1; ++rival) {
      const double part = rival * (1.0 / (CARS - 2));
      const double position = (1.0 - part) * nearest + part * farthest;
      const double segment = std::floor(position);
      RoadPlace place = MiddleOfRoad(static_cast<int>(segment),
                                     static_cast<float>(position - segment));
      int lap = 0;
      GoRound(course, place, lap);
      while (IsGap(course, place.segment)) {
        const double along = place.along + GAP_STEP;
        place.along = static_cast<float>(along);
        if (along > 1.0) {
          ++place.segment;
          place.along = static_cast<float>(place.along - 1.0);
          GoRound(course, place, lap);
        }
      }
      // Never right on the player.
      const double apart = (double{place.along} + place.segment) - playerAt;
      if (-NEAR_PLAYER < apart && apart < NEAR_PLAYER) {
        place.along = static_cast<float>(place.along - STEP_BACK);
      }
      cars.push_back(
          SelfDriving(course, place, lap, SELF_DRIVING_MACHINE, FULL_POWER));
    }
    return cars;
  }

  Car DemoCar(const Course& course) {
    constexpr float HALFWAY = 0.5f;
    constexpr double GAP_STEP = 0.2;
    RoadPlace place = MiddleOfRoad(SegmentsOf(course) - 2, HALFWAY);
    int lap = 0;
    if (IsGap(course, place.segment)) {
      // In double all the way, unlike the grid's.
      double along = place.along;
      while (IsGap(course, place.segment)) {
        along += GAP_STEP;
        if (along > 1.0) {
          along -= 1.0;
          ++place.segment;
          GoRound(course, place, lap);
        }
      }
      place.along = static_cast<float>(along);
    }
    // Its machine is 0 here, unlike in a race: only its flame shows it.
    return SelfDriving(course, place, lap, 0, FULL_POWER);
  }

  int PlaceInRace(const Course& course, const std::vector<Car>& cars) {
    const int segments = SegmentsOf(course);
    const auto distance = [&](const CarState& car) {
      return double{car.place.along} + (car.lap * segments + car.place.segment);
    };
    const double player = distance(cars.front().State());
    int place = 1;
    for (std::size_t car = 1; car < cars.size(); ++car) {
      // The others' are rounded to float, the player's isn't.
      if (player < static_cast<float>(distance(cars.at(car).State()))) {
        ++place;
      }
    }
    return place;
  }

}  // namespace ace::game
