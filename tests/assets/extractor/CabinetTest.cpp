#include "assets/DataError.hpp"
#include "assets/extractor/Cabinet.hpp"
#include "assets/extractor/MadeCabinets.hpp"

#include <catch2/catch_test_macros.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using ace::assets::DataError;
using ace::assets::extractor::Cabinet;

namespace {

  using Content = std::vector<std::uint8_t>;

  Content FromHex(std::string_view hex) {
    Content bytes;
    for (; !hex.empty(); hex.remove_prefix(2)) {
      const std::string digits(hex.substr(0, 2));
      bytes.push_back(
          static_cast<std::uint8_t>(std::stoul(digits, nullptr, 16)));
    }
    return bytes;
  }

  void Add16(Content& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8U));
  }

  void Add32(Content& bytes, std::uint32_t value) {
    Add16(bytes, value & 0xFFFFU);
    Add16(bytes, value >> 16U);
  }

  void AddText(Content& bytes, std::string_view text) {
    bytes.insert(bytes.end(), text.begin(), text.end());
    bytes.push_back(0);
  }

  // A cabinet of two unpacked files, "one" and "two", that names a next
  // cabinet, as the game's installer does.
  Content PlainCabinet(std::string_view secondName = "two.txt") {
    constexpr std::uint32_t HEADER_SIZE = 36;
    constexpr std::uint32_t FILE_SIZE = 16;
    Content names;
    AddText(names, "next.cab");
    AddText(names, "disk 2");
    const auto filesAt =
        static_cast<std::uint32_t>(HEADER_SIZE + names.size() + 8);
    const auto blockAt = static_cast<std::uint32_t>(filesAt + 2 * FILE_SIZE +
                                                    8 + secondName.size() + 1);

    Content cabinet;
    AddText(cabinet, "MSCF");
    cabinet.pop_back();
    Add32(cabinet, 0);
    Add32(cabinet, blockAt + 8 + 6);
    Add32(cabinet, 0);
    Add32(cabinet, filesAt);
    Add32(cabinet, 0);
    Add16(cabinet, 0x0103);
    Add16(cabinet, 1);  // folders
    Add16(cabinet, 2);  // files
    Add16(cabinet, 2);  // there is a next cabinet
    Add32(cabinet, 0);
    cabinet.insert(cabinet.end(), names.begin(), names.end());
    Add32(cabinet, blockAt);
    Add16(cabinet, 1);  // blocks
    Add16(cabinet, 0);  // not packed
    for (const std::uint32_t offset : {0U, 3U}) {
      Add32(cabinet, 3);
      Add32(cabinet, offset);
      Add16(cabinet, 0);
      Add16(cabinet, 0);
      Add32(cabinet, 0);
      AddText(cabinet, offset == 0 ? "one.txt" : secondName);
    }
    Add32(cabinet, 0);  // no checksum
    Add16(cabinet, 6);
    Add16(cabinet, 6);
    AddText(cabinet, "onetwo");
    cabinet.pop_back();
    return cabinet;
  }

  // The pseudo-random numbers the files in MadeCabinets.hpp were made with.
  class Numbers {
  public:
    explicit Numbers(std::uint32_t seed) : state(seed) {}
    std::uint32_t Next() {
      state = (state * 1103515245U + 12345U) & 0x7FFFFFFFU;
      return state >> 16U;
    }

  private:
    std::uint32_t state;
  };

  Content NoiseFile() {
    Numbers numbers(2);
    Content file;
    while (file.size() < 301) {
      file.push_back(static_cast<std::uint8_t>(numbers.Next() % 256));
    }
    return file;
  }

  // Repeats of earlier parts, always a multiple of 8 bytes back.
  Content RecordsFile() {
    Numbers numbers(1);
    Content file;
    while (file.size() < 40000) {
      for (int i = 0; i < 8; ++i) {
        file.push_back(static_cast<std::uint8_t>(numbers.Next() % 256));
      }
      const std::size_t back = 8 * (1 + numbers.Next() % (file.size() / 8));
      const std::size_t count = std::size_t{8} * (20 + numbers.Next() % 60);
      for (std::size_t i = 0; i < count; ++i) {
        file.push_back(file.at(file.size() - back));
      }
    }
    return file;
  }

  // x86 calls from many places to byte 3000.
  Content CallsFile() {
    Content file;
    for (std::int32_t at = 0; at < 6000; at += 12) {
      file.push_back(0xE8);
      Add32(file, std::bit_cast<std::uint32_t>(3000 - (at + 5)));
      for (const int byte : {0x90, 0x8B, 0xC3, 0, 0, 0, 0}) {
        file.push_back(static_cast<std::uint8_t>(byte));
      }
    }
    return file;
  }

}  // namespace

TEST_CASE("a plain cabinet lists and unpacks its files") {
  const Content content = PlainCabinet();
  const Cabinet cabinet(content);
  REQUIRE(cabinet.Files().size() == 2);
  CHECK(cabinet.Files().at(0).name == "one.txt");
  CHECK(cabinet.Files().at(1).name == "two.txt");
  CHECK(cabinet.Files().at(1).offset == 3);
  CHECK(cabinet.Files().at(1).size == 3);
  CHECK(cabinet.Unpack() == Content{'o', 'n', 'e', 't', 'w', 'o'});
}

TEST_CASE("the cabinet is found inside a program") {
  // The signature alone, as in a self-extractor's code, is not enough.
  Content program{'M', 'Z', 'M', 'S', 'C', 'F', 'M', 'S', 'C', 'F', 1, 2, 3};
  CHECK_THROWS_AS(Cabinet::FindIn(program), DataError);
  const Content cabinet = PlainCabinet();
  program.insert(program.end(), cabinet.begin(), cabinet.end());
  program.resize(program.size() + 50);
  CHECK(Cabinet::FindIn(program).Files().size() == 2);
}

TEST_CASE("a damaged cabinet is refused") {
  const Content good = PlainCabinet();
  // Cut anywhere, it must fail cleanly.
  for (std::size_t size = 0; size < good.size(); ++size) {
    const Content cut(good.begin(),
                      good.begin() + static_cast<std::ptrdiff_t>(size));
    CHECK_THROWS_AS(Cabinet(cut), DataError);
  }
  CHECK_THROWS_AS(Cabinet(PlainCabinet("..\\evil")), DataError);
  CHECK_THROWS_AS(Cabinet(PlainCabinet("a/b.txt")), DataError);

  Content checked = FromHex(ace::tests::CALLS_CABINET);
  checked.back() ^= 1U;
  CHECK_THROWS_AS(Cabinet(checked), DataError);
}

TEST_CASE("LZX data packed by makecab unpacks to the files it was made of") {
  const auto unpack = [](std::string_view hex) {
    const Content content = FromHex(hex);
    return Cabinet(content).Unpack();
  };
  CHECK(unpack(ace::tests::CALLS_CABINET) == CallsFile());
  CHECK(unpack(ace::tests::NOISE_CABINET) == NoiseFile());
  CHECK(unpack(ace::tests::RECORDS_CABINET) == RecordsFile());
}

TEST_CASE("damaged LZX data fails cleanly") {
  // The packed bytes of records.bin, one changed at a time: every change
  // must end in an error or in data of the right size.
  const Content content = FromHex(ace::tests::RECORDS_CABINET);
  constexpr std::size_t BLOCK_AT = 36 + 8 + 16 + 12;
  constexpr std::size_t PACKED_AT = BLOCK_AT + 8;
  constexpr std::size_t UNPACKED_SIZE = 32768;
  const std::size_t packedSize =
      content.at(BLOCK_AT + 4) + std::size_t{256} * content.at(BLOCK_AT + 5);
  int refused = 0;
  for (std::size_t at = 0; at < packedSize; at += 3) {
    Content packed(
        content.begin() + PACKED_AT,
        content.begin() + PACKED_AT + static_cast<std::ptrdiff_t>(packedSize));
    packed.at(at) ^= 0x5AU;
    const std::vector<ace::assets::extractor::PackedBlock> blocks{
        {.data = packed, .unpackedSize = UNPACKED_SIZE},
    };
    std::size_t size = UNPACKED_SIZE;
    try {
      size = ace::assets::extractor::UnpackLzx(21, blocks).size();
    } catch (const DataError&) {
      ++refused;
    }
    CHECK(size == UNPACKED_SIZE);
  }
  CHECK(refused > 0);
}
