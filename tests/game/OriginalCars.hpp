#pragma once

#include "PlayerFiles.hpp"
#include "game/car/Car.hpp"
#include "game/car/CarState.hpp"
#include "math/space/Pose.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

// Cars of the original game, from our local notes: its own code, run in an
// emulator, and recordings of it (analysis/phase2/tracer/car.py writes the
// files and says how; analysis/remix/reference.py does it with the remix's).
// Tests that use them are skipped without them.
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
    explicit OriginalFile(std::string_view name,
                          std::string_view folder = "phase2/car")
        : bytes(LocalFile("analysis/" + std::string(folder) + "/" +
                          std::string(name))) {}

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
      state.drivesItself = Int() != 0;
      return car;
    }

    std::uint64_t Hash() {
      const std::uint64_t low = Word();
      const std::uint64_t high = Word();
      return low | high << 32U;
    }

    // Position, right, up, forward.
    math::Pose ReadPose() {
      return Pose();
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

  // What car.py hashes of a car in fleet.bin: its words in the files' order,
  // without how it is drawn, by FNV-1a.
  inline std::uint64_t OriginalHash(const game::CarState& car) {
    std::uint64_t hash = 0xCBF29CE484222325U;
    const auto add = [&hash](std::uint32_t word) {
      for (unsigned byte = 0U; byte < 4U; ++byte) {
        hash ^= (word >> (8U * byte)) & 0xFFU;
        hash *= 0x100000001B3U;
      }
    };
    const auto addInt = [&](int value) {
      add(std::bit_cast<std::uint32_t>(value));
    };
    const auto addFloat = [&](float value) {
      add(std::bit_cast<std::uint32_t>(value));
    };
    const auto addPlace = [&](const game::RoadPlace& place) {
      addInt(place.segment);
      addFloat(place.along);
      addInt(place.lane);
      addFloat(place.across);
      addFloat(place.height);
    };
    const auto addVector = [&](const math::Vector3& vector) {
      addFloat(vector.x);
      addFloat(vector.y);
      addFloat(vector.z);
    };
    addInt(car.machine);
    addPlace(car.place);
    addVector(car.pose.position);
    addVector(car.pose.orientation.right);
    addVector(car.pose.orientation.up);
    addVector(car.pose.orientation.forward);
    addVector(car.velocity);
    addFloat(car.thrust);
    addFloat(car.steering);
    addInt(car.isOnCourse ? 1 : 0);
    addInt(car.isBetweenWalls ? 1 : 0);
    addInt(car.hasRoad ? 1 : 0);
    addInt(car.isInAir ? 1 : 0);
    addInt(car.airAge);
    addInt(car.lap);
    addFloat(car.power);
    addInt(car.hitAge);
    addInt(car.zone.isActive ? 1 : 0);
    addInt(static_cast<int>(car.zone.kind));
    addInt(car.zone.age);
    addInt(car.zone.ramp);
    addPlace(car.zone.takeOff);
    addInt(car.drivesItself ? 1 : 0);
    return hash;
  }

}  // namespace ace::tests
