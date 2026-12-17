#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ace::assets {

  using Bytes = std::span<const std::uint8_t>;

  // Reads little-endian values one after another from a block of bytes, or
  // from any place in it. Throws DataError instead of reading past the end.
  class ByteReader {
  public:
    // what names the data in error messages: "the cabinet's header".
    ByteReader(Bytes data, std::string_view what);

    std::uint8_t ReadU8();
    std::uint16_t ReadU16();
    std::uint32_t ReadU32();

    // Returns the next count bytes and moves past them.
    Bytes ReadBytes(std::size_t count);

    // Returns the text up to the next zero byte and moves past the zero.
    std::string_view ReadText();

    [[nodiscard]] std::size_t Position() const;
    void Seek(std::size_t position);

  private:
    Bytes data;
    std::string_view what;
    std::size_t position = 0;
  };

}  // namespace ace::assets
