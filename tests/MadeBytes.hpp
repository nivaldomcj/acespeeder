#pragma once

#include <cstdint>
#include <vector>

namespace ace::tests {

  // Add a number to a file made by a test, its lowest byte first.
  inline void Add16(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8U));
  }

  inline void Add32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    Add16(bytes, value & 0xFFFFU);
    Add16(bytes, value >> 16U);
  }

}  // namespace ace::tests
