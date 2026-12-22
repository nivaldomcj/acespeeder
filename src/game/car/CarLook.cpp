#include "game/car/CarLook.hpp"

#include "game/base/Ticks.hpp"
#include "game/course/Road.hpp"
#include "math/numbers/Trigonometry.hpp"
#include "math/space/Orientation.hpp"

#include <cstddef>

namespace ace::game {

  namespace {

    // The height at which the machine is drawn. The original leaves all of
    // this out in a tick whose push has no part along the world's z axis at
    // all, which hardly ever happens and looks like a slip.
    float HeightOf(const CarState& car, double screenTime, float chance) {
      constexpr double BOBS = 1.2;
      constexpr double BOB = 0.05;
      constexpr double TREMBLE = 0.03;
      constexpr int DIP_TICKS = 10;
      constexpr double DIP = 2.0;
      constexpr double DIP_PART = 0.1 * 3.14;
      auto height =
          static_cast<float>(math::Sin(screenTime * BOBS) * car.thrust * BOB +
                             chance * TREMBLE + car.place.height);
      if (!car.isInAir && car.airAge < DIP_TICKS) {
        height =
            static_cast<float>(height - DIP * math::Sin(car.airAge * DIP_PART));
      }
      return height;
    }

    math::Orientation Leaning(const CarState& car) {
      constexpr double ROLL = 8.0;
      constexpr double TURN = 2.5;
      const auto roll = static_cast<float>(car.steering * ROLL);
      const auto turn = static_cast<float>(car.steering * TURN);
      return math::AroundY(turn) * (math::AroundZ(roll) * car.pose.orientation);
    }

    // How far a hit shakes the machine off its place.
    math::Vector3 ShakeOf(const CarState& car, const CarLook::Chance& chance) {
      constexpr int SHAKE_TICKS = 15;
      constexpr float FARTHEST = 1.5f;
      if (car.hitAge >= SHAKE_TICKS) {
        return {};
      }
      const float left = 1.0f - static_cast<float>(car.hitAge) / SHAKE_TICKS;
      return ToWorld(
          {
              .x = FARTHEST * left * chance.right,
              .z = FARTHEST * left * chance.forward,
          },
          car.pose.orientation);
    }

    // It lies flat on the road and points the machine's way.
    std::optional<math::Pose> ShadowOf(const Course& course,
                                       const CarState& car,
                                       const math::Orientation& machine) {
      constexpr float LOWEST = 10.0f;
      const CourseSegment& segment =
          course.segments.at(static_cast<std::size_t>(car.place.segment));
      const float margin = segment.kind == RoadKind::SLAB ? 0.05f : 0.02f;
      const bool hasRoadBelow =
          segment.surfaces.at(ROAD_LANE) != 0 && margin < car.place.across &&
          car.place.across < 1.0f - margin && car.place.height > LOWEST;
      if (!hasRoadBelow) {
        return std::nullopt;
      }
      RoadPlace place = car.place;
      place.height = SHADOW_HEIGHT;
      const math::Orientation road = RoadOrientation(course, place);
      const math::Vector3 ahead = ToLocal(road.forward, machine);
      const math::Vector3 forward{.x = -ahead.x, .z = ahead.z};
      if (Length(forward) == 0.0f) {
        return std::nullopt;
      }
      return math::Pose{
          .position = PositionInWorld(course, place),
          .orientation = math::Facing({}, forward) * road,
      };
    }

  }  // namespace

  CarLook::Poses CarLook::PosesOf(const Course& course, const CarState& car,
                                  double screenTime, const Chance& chance) {
    RoadPlace place = car.place;
    place.height = HeightOf(car, screenTime, chance.bob);
    const math::Vector3 shake = ShakeOf(car, chance);
    Poses poses{
        .machine =
            {
                .position = PositionInWorld(course, place) + shake,
                .orientation = Leaning(car),
            },
    };
    poses.shadow = ShadowOf(course, car, poses.machine.orientation);
    if (poses.shadow) {
      poses.shadow->position = poses.shadow->position + shake;
    }
    return poses;
  }

  CarLook::CarLook(const Course& course, const Car& car, std::uint64_t seed)
      : random(seed) {
    const Poses poses = PosesOf(course, car.State(), 0.0, {});
    machine = Motion(poses.machine);
    if (poses.shadow) {
      shadow.emplace(*poses.shadow);
    }
    push = car.Push();
  }

  void CarLook::Advance(const Course& course, const Car& car, int ticks) {
    constexpr int STEPS = 1000;
    const auto next = [this] {
      return static_cast<float>(random.Below(STEPS)) / STEPS;
    };
    const float bob = next();
    const float right = next();
    const float forward = next();
    const Poses poses =
        PosesOf(course, car.State(), double{SCREEN_TIME_PER_TICK} * ticks,
                {.bob = bob, .right = right, .forward = forward});
    machine.MoveTo(poses.machine);
    FollowShadow(poses.shadow);
    push = car.Push();
  }

  void CarLook::FollowShadow(const std::optional<math::Pose>& next) {
    // Where the road steps up or down, the car stays where it is but its
    // shadow is on the other road at once.
    constexpr float LONGEST_LEAD = 50.0f;
    if (!next) {
      shadow.reset();
      return;
    }
    const auto lastStep = [](const Motion& motion) {
      return Length(motion.Now().position - motion.At(0.0f).position);
    };
    const bool isCut =
        !shadow || Length(next->position - shadow->Now().position) >
                       lastStep(machine) + LONGEST_LEAD;
    if (isCut) {
      shadow.emplace(*next);
    } else {
      shadow->MoveTo(*next);
    }
  }

  void CarLook::Fall(const Car& car) {
    machine.MoveTo(car.State().pose);
    shadow.reset();
    push = car.Push();
  }

  void CarLook::Stay() {
    machine.MoveTo(machine.Now());
    if (shadow) {
      shadow->MoveTo(shadow->Now());
    }
  }

  CarPicture CarLook::At(float part) const {
    CarPicture picture{.machine = machine.At(part), .push = push};
    if (shadow) {
      picture.shadow = shadow->At(part);
    }
    return picture;
  }

  void CarLook::AddTo(Fingerprint& fingerprint) const {
    machine.AddTo(fingerprint);
    fingerprint.Add(shadow.has_value());
    if (shadow) {
      shadow->AddTo(fingerprint);
    }
    fingerprint.Add(push);
    random.AddTo(fingerprint);
  }

}  // namespace ace::game
