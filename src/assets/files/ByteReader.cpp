#include "assets/files/ByteReader.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <string>

namespace ace::assets {

  ByteReader::ByteReader(Bytes data, std::string_view what)
      : data(data), what(what) {}

  std::uint8_t ByteReader::ReadU8() {
    return ReadBytes(1).front();
  }

  std::uint16_t ByteReader::ReadU16() {
    const std::uint32_t low = ReadU8();
    const std::uint32_t high = ReadU8();
    return static_cast<std::uint16_t>(high << 8U | low);
  }

  std::uint32_t ByteReader::ReadU32() {
    const std::uint32_t low = ReadU16();
    const std::uint32_t high = ReadU16();
    return high << 16U | low;
  }

  Bytes ByteReader::ReadBytes(std::size_t count) {
    if (count > data.size() - position) {
      throw DataError(std::string(what) + " ends too early");
    }
    const Bytes bytes = data.subspan(position, count);
    position += count;
    return bytes;
  }

  std::string_view ByteReader::ReadText() {
    const Bytes rest = data.subspan(position);
    const auto zero = std::ranges::find(rest, std::uint8_t{0});
    if (zero == rest.end()) {
      throw DataError(std::string(what) + " has a text without an end");
    }
    const auto length = static_cast<std::size_t>(zero - rest.begin());
    position += length + 1;
    // Plain bytes seen as characters: the one cast text in a file needs.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    return {reinterpret_cast<const char*>(rest.data()), length};
  }

  std::size_t ByteReader::Position() const {
    return position;
  }

  void ByteReader::Seek(std::size_t newPosition) {
    if (newPosition > data.size()) {
      throw DataError(std::string(what) + " points past its end");
    }
    position = newPosition;
  }

}  // namespace ace::assets
