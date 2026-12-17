#pragma once

#include "PlayerFiles.hpp"
#include "game/Car.hpp"
#include "game/CarState.hpp"
#include "math/Pose.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

// Cars of the original game, from our local notes: its own code, run in an
// emulator, and recordings of it (analysis/phase2/tracer/car.py writes the
// files and says how). Tests that use them are skipped without them.
namespace ace::tests {

  // A car, and how the original draws it when its random numbers are 0.
  struct OriginalCar {
    game::CarState state;
    math::Pose drawn;
    bool hasShadow = false;
    math::Pose shadow;
  };

  // Reads one of those files from start to end.
  class OriginalFile {
  public:
    explicit OriginalFile(std::string_view name)
        : bytes(LocalFile("analysis/phase2/car/" + std::string(name))) {}

    [[nodiscard]] bool IsAtEnd() const {
      return at == bytes.size();
    }

    int Int() {
      return std::bit_cast<std::int32_t>(Word());
    }

    float Float() {
      return std::bit_cast<float>(Word());
    }

    OriginalCar Car() {
      OriginalCar car;
      game::CarState& state = car.state;
      state.machine = Int();
      state.place = Place();
      state.pose = Pose();
      state.velocity = Vector();
      state.thrust = Float();
      state.steering = Float();
      state.isOnCourse = Int() != 0;
      state.isBetweenWalls = Int() != 0;
      state.hasRoad = Int() != 0;
      state.isInAir = Int() != 0;
      state.airAge = Int();
      state.lap = Int();
      state.power = Float();
      state.hitAge = Int();
      state.zone.isActive = Int() != 0;
      state.zone.kind = static_cast<game::ZoneKind>(Int());
      state.zone.age = Int();
      state.zone.ramp = Int();
      state.zone.takeOff = Place();
      car.drawn = Pose();
      car.hasShadow = Int() != 0;
      car.shadow = Pose();
      return car;
    }

    // Four for the button, two for right, one for left.
    game::CarInput Input() {
      const int code = Int();
      return {
          .button = code >= 4,
          .left = code % 2 == 1,
          .right = code % 4 >= 2,
      };
    }

  private:
    std::uint32_t Word() {
      std::array<std::uint8_t, 4> word{};
      for (std::uint8_t& byte : word) {
        byte = bytes.at(at++);
      }
      return std::bit_cast<std::uint32_t>(word);
    }

    game::RoadPlace Place() {
      game::RoadPlace place;
      place.segment = Int();
      place.along = Float();
      place.lane = Int();
      place.across = Float();
      place.height = Float();
      return place;
    }

    math::Vector3 Vector() {
      const float x = Float();
      const float y = Float();
      const float z = Float();
      return {.x = x, .y = y, .z = z};
    }

    math::Pose Pose() {
      math::Pose pose;
      pose.position = Vector();
      pose.orientation.right = Vector();
      pose.orientation.up = Vector();
      pose.orientation.forward = Vector();
      return pose;
    }

    std::vector<std::uint8_t> bytes;
    std::size_t at = 0;
  };

}  // namespace ace::tests
