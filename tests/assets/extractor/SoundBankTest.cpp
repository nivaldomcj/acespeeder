#include "MadeBytes.hpp"
#include "PlayerFiles.hpp"
#include "assets/DataError.hpp"
#include "assets/DataFolder.hpp"
#include "assets/extractor/SoundBank.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

using ace::assets::DataError;
using ace::assets::DataFolder;
using ace::assets::extractor::SoundBank;
using ace::tests::Add16;
using ace::tests::Add32;
using ByteList = std::vector<std::uint8_t>;

namespace {

  void AddPart(ByteList& bytes, std::string_view tag, const ByteList& content) {
    bytes.insert(bytes.end(), tag.begin(), tag.end());
    Add32(bytes, static_cast<std::uint32_t>(content.size()));
    bytes.insert(bytes.end(), content.begin(), content.end());
  }

  struct Connection {
    std::uint32_t source = 0;
    std::uint32_t destination = 0;
    std::uint32_t scale = 0;
  };

  // A bank whose only instrument is made of these connections.
  ByteList MadeBank(const std::vector<Connection>& connections) {
    ByteList articulation;
    Add32(articulation, 8);
    Add32(articulation, static_cast<std::uint32_t>(connections.size()));
    for (const Connection& connection : connections) {
      Add16(articulation, connection.source);
      Add16(articulation, 0);
      Add16(articulation, connection.destination);
      Add16(articulation, 0);
      Add32(articulation, connection.scale);
    }
    ByteList list{'l', 'a', 'r', 't'};
    AddPart(list, "art1", articulation);
    ByteList all{'D', 'L', 'S', ' '};
    // Of an odd size, so that the next part starts a byte later.
    AddPart(all, "vers", {1, 2, 3});
    all.push_back(0);
    AddPart(all, "LIST", list);
    ByteList file;
    AddPart(file, "RIFF", all);
    return file;
  }

}  // namespace

TEST_CASE("how long a note holds is put right, and nothing else") {
  constexpr std::uint32_t VOLUME = 0x20A;
  constexpr std::uint32_t PITCH = 0x30E;
  const ByteList wrong = MadeBank({
      {.destination = VOLUME, .scale = 981},
      {.destination = PITCH, .scale = 1000},
      {.destination = VOLUME, .scale = 0},
      {.destination = VOLUME, .scale = 981 * 65'536},
      {.source = 2, .destination = VOLUME, .scale = 981},
      {.destination = 0x209, .scale = 981},
  });
  const ByteList right = MadeBank({
      {.destination = VOLUME, .scale = 981 * 65'536},
      {.destination = PITCH, .scale = 1000 * 65'536},
      {.destination = VOLUME, .scale = 0},
      {.destination = VOLUME, .scale = 981 * 65'536},
      {.source = 2, .destination = VOLUME, .scale = 981},
      {.destination = 0x209, .scale = 981},
  });
  CHECK(SoundBank(wrong).Content() == right);
  CHECK(SoundBank(right).Content() == right);
}

TEST_CASE("what is not a whole sound bank is refused") {
  CHECK_THROWS_AS(SoundBank({}), DataError);
  ByteList other;
  AddPart(other, "RIFF", {'W', 'A', 'V', 'E', 0, 0, 0, 0});
  CHECK_THROWS_AS(SoundBank(other), DataError);
  ByteList cut = MadeBank({{.destination = 0x20A, .scale = 981}});
  cut.resize(cut.size() - 4);
  CHECK_THROWS_AS(SoundBank(cut), DataError);
}

TEST_CASE("the data folder has one sound bank, the last one added") {
  const ace::tests::TemporaryFolder folder("bank");
  const std::filesystem::path data = folder.Path() / "data";
  const SoundBank dls(MadeBank({}));
  ByteList content;
  AddPart(content, "RIFF", {'s', 'f', 'b', 'k', 0, 0, 0, 0});
  const SoundBank sf2(content);
  CHECK_THROWS_AS(dls.WriteTo(data), DataError);
  DataFolder::Begin(data);
  DataFolder::Finish(data);
  dls.WriteTo(data);
  CHECK(std::filesystem::exists(data / "bank" / "bank.dls"));
  sf2.WriteTo(data);
  CHECK(std::filesystem::exists(data / "bank" / "bank.sf2"));
  CHECK(!std::filesystem::exists(data / "bank" / "bank.dls"));
}

TEST_CASE("the Mac's own bank has 945 levels to put right") {
  const std::filesystem::path mac =
      "/System/Library/Components/CoreAudio.component/Contents/Resources/"
      "gs_instruments.dls";
  if (!std::filesystem::exists(mac)) {
    SKIP("needs the Mac's sound bank");
  }
  const ByteList before = ace::assets::ReadFile(mac);
  const SoundBank bank(before);
  REQUIRE(bank.Content().size() == before.size());
  int changed = 0;
  for (std::size_t i = 0; i < before.size(); ++i) {
    changed += before.at(i) != bank.Content().at(i) ? 1 : 0;
  }
  // All four bytes of each.
  CHECK(changed == 945 * 4);
}
