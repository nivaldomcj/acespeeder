#pragma once

#include "assets/files/ByteReader.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ace::assets::extractor {

  // The memory of a 32-bit Windows program as it is right after loading:
  // its sections at their addresses, zeros in between, and a stack of its
  // own. Any access outside them throws DataError.
  class ProgramMemory {
  public:
    static constexpr std::uint32_t STACK_TOP = 0x10100000;

    // program is the bytes of the .exe file.
    explicit ProgramMemory(Bytes program);

    // T is a number; the program's are little-endian, like every processor
    // we build on.
    template <typename T>
    [[nodiscard]] T Read(std::uint32_t address) const {
      std::array<std::uint8_t, sizeof(T)> bytes{};
      std::ranges::copy(At(address, sizeof(T)), bytes.begin());
      return std::bit_cast<T>(bytes);
    }

    template <typename T>
    void Write(std::uint32_t address, T value) {
      std::ranges::copy(
          std::bit_cast<std::array<std::uint8_t, sizeof(T)>>(value),
          At(address, sizeof(T)).begin());
    }

    // The text at the address, up to its zero byte.
    [[nodiscard]] std::string ReadText(std::uint32_t address) const;

  private:
    static_assert(std::endian::native == std::endian::little);

    [[nodiscard]] Bytes At(std::uint32_t address, std::size_t size) const;
    [[nodiscard]] std::span<std::uint8_t> At(std::uint32_t address,
                                             std::size_t size);

    std::uint32_t imageBase = 0;
    std::vector<std::uint8_t> image;
    std::vector<std::uint8_t> stack;
  };

}  // namespace ace::assets::extractor
