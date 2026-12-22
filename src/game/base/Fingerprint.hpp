#pragma once

#include "math/space/Pose.hpp"

#include <bit>
#include <concepts>
#include <cstdint>

namespace ace::game {

  // A number that stands for a state of the game: two runs with the same
  // fingerprints went the same way, down to the last bit. Values are added
  // one by one, never as raw memory, whose gaps can hold anything.
  class Fingerprint {
  public:
    void Add(std::integral auto value) {
      // FNV-1a, on 64 bits at a time.
      hash = (hash ^ static_cast<std::uint64_t>(value)) * 0x100000001B3U;
      // Spreads the high bits, which would never reach the low ones.
      hash ^= hash >> 32U;
    }

    void Add(float value) {
      Add(std::bit_cast<std::uint32_t>(value));
    }

    void Add(double value) {
      Add(std::bit_cast<std::uint64_t>(value));
    }

    void Add(const math::Vector3& value) {
      Add(value.x);
      Add(value.y);
      Add(value.z);
    }

    void Add(const math::Pose& value) {
      Add(value.position);
      Add(value.orientation.right);
      Add(value.orientation.up);
      Add(value.orientation.forward);
    }

    [[nodiscard]] std::uint64_t Value() const {
      return hash;
    }

  private:
    std::uint64_t hash = 0xCBF29CE484222325U;
  };

}  // namespace ace::game
