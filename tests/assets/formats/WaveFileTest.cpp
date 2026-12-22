#include "MadeBytes.hpp"
#include "assets/files/DataError.hpp"
#include "assets/formats/WaveFile.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

using ace::assets::DataError;
using ace::assets::ReadWave;
using ace::assets::Recording;
using ace::tests::Add16;
using ace::tests::Add32;
using ByteList = std::vector<std::uint8_t>;

namespace {

  void AddText(ByteList& bytes, std::string_view text) {
    bytes.insert(bytes.end(), text.begin(), text.end());
  }

  struct Kind {
    std::uint32_t format = 1;
    std::uint32_t channels = 1;
    std::uint32_t bits = 8;
  };

  ByteList MadeWave(const Kind& kind, const ByteList& samples) {
    ByteList file;
    AddText(file, "RIFF");
    Add32(file, 0);
    AddText(file, "WAVE");
    AddText(file, "fmt ");
    Add32(file, 16);
    Add16(file, kind.format);
    Add16(file, kind.channels);
    Add32(file, 22'050);
    Add32(file, 22'050);
    Add16(file, 1);
    Add16(file, kind.bits);
    // A part nobody asked for, of an odd size.
    AddText(file, "fact");
    Add32(file, 3);
    file.insert(file.end(), {9, 9, 9, 0});
    AddText(file, "data");
    Add32(file, static_cast<std::uint32_t>(samples.size()));
    file.insert(file.end(), samples.begin(), samples.end());
    return file;
  }

}  // namespace

TEST_CASE("a WAV file of 8 or 16 bits is read") {
  const Recording small = ReadWave(MadeWave({}, {128, 0, 192}), "small");
  CHECK(small.rate == 22'050);
  CHECK(small.samples == std::vector{0.0f, -1.0f, 0.5f});
  const Recording large =
      ReadWave(MadeWave({.bits = 16}, {0, 0, 0, 0x80, 0, 0x40}), "large");
  CHECK(large.samples == std::vector{0.0f, -1.0f, 0.5f});
}

TEST_CASE("a WAV file the game can't play is refused") {
  const ByteList good = MadeWave({}, {128, 0, 192});
  CHECK_THROWS_AS(ReadWave({}, "empty"), DataError);
  CHECK_THROWS_AS(ReadWave(ByteList{'M', 'T', 'h', 'd'}, "other"), DataError);
  CHECK_THROWS_AS(ReadWave(MadeWave({.format = 2}, {1}), "packed"), DataError);
  CHECK_THROWS_AS(ReadWave(MadeWave({.channels = 2}, {1, 1}), "two"),
                  DataError);
  CHECK_THROWS_AS(ReadWave(MadeWave({.bits = 24}, {1, 1, 1}), "24"), DataError);
  CHECK_THROWS_AS(ReadWave(MadeWave({}, {}), "silent"), DataError);
  CHECK_THROWS_AS(ReadWave(std::span(good).first(good.size() - 1), "cut short"),
                  DataError);
}
