#include "MadeSong.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/formats/MidiFile.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

using ace::assets::DataError;
using ace::assets::MidiEvent;
using ace::assets::ReadSong;
using ace::assets::Song;
using ace::tests::MadeSong;
using Catch::Approx;

TEST_CASE("a song's tracks are played together, at its tempo") {
  const Song song = ReadSong(
      MadeSong({
          // A quarter second to a quarter note, then half a second from the
          // second one on.
          {
              0,
              0xFF,
              0x51,
              3,
              0x03,
              0xD0,
              0x90,
              100,
              0xFF,
              0x51,
              3,
              0x07,
              0xA1,
              0x20,
              0,
              0xFF,
              0x2F,
              0,
          },
          // The second note has no status of its own.
          {
              0,
              0x90,
              60,
              100,
              50,
              62,
              101,
              0x81,
              0x16,
              0x80,
              60,
              0,
              0,
              0xFF,
              0x2F,
              0,
          },
          // A message for one kind of synthesizer, a program, a name.
          {
              0,
              0xF0,
              3,
              0x7E,
              0x7F,
              0xF7,
              0,
              0xC1,
              30,
              0,
              0xFF,
              3,
              1,
              'x',
              0,
              0xFF,
              0x2F,
              0,
          },
      }),
      "made");
  REQUIRE(song.events.size() == 4);
  CHECK(song.events.at(0) ==
        MidiEvent{.status = 0x90, .first = 60, .second = 100});
  CHECK(song.events.at(1) == MidiEvent{.status = 0xC1, .first = 30});
  CHECK(song.events.at(2).first == 62);
  CHECK(song.events.at(2).second == 101);
  CHECK(song.events.at(2).time == Approx(0.125));
  // 50 + 150 ticks: 100 at the first tempo, 100 at the second.
  CHECK(song.events.at(3).time == Approx(0.75));
  CHECK(song.length == Approx(0.75));
}

TEST_CASE("a song that can't be played is refused") {
  const std::vector<std::uint8_t> good =
      MadeSong({{0, 0x90, 60, 100, 0, 0xFF, 0x2F, 0}});
  CHECK(ReadSong(good, "good").events.size() == 1);
  CHECK_THROWS_AS(ReadSong({}, "empty"), DataError);
  CHECK_THROWS_AS(ReadSong(std::span(good).first(good.size() - 4), "short"),
                  DataError);
  CHECK_THROWS_AS(ReadSong(MadeSong({{0}}, 2), "type 2"), DataError);
  // A value without any status before it, and a note that is too high.
  CHECK_THROWS_AS(ReadSong(MadeSong({{0, 60, 100}}), "none"), DataError);
  CHECK_THROWS_AS(ReadSong(MadeSong({{0, 0x90, 0x90, 60}}), "large"),
                  DataError);
  // One that is too loud is as loud as can be.
  CHECK(ReadSong(MadeSong({{0, 0xB0, 7, 130}}), "loud").events.at(0).second ==
        127);
  CHECK_THROWS_AS(ReadSong(MadeSong({{0xFF, 0xFF, 0xFF, 0xFF, 0x7F}}), "long"),
                  DataError);
}

// How long they are and how many notes sound at once (docs/formats.md).
TEST_CASE("the game's eight songs are read whole") {
  const std::map<std::string, double> lengths{
      {"BlackJackMayol.mid", 100.8}, {"PhutaMusicA.mid", 126.1},
      {"DeadendCorner.mid", 94.2},   {"PhutaMusicB.mid", 123.6},
      {"MagicalParty.mid", 107.2},   {"PhutaMusicC.mid", 117.5},
      {"AquaGunShoot.mid", 107.5},   {"DeepBlueMayol.mid", 161.0},
  };
  const auto files = ace::tests::GameFiles(".mid");
  CHECK(files.size() == lengths.size());
  for (const auto& [name, content] : files) {
    CAPTURE(name);
    const Song song = ReadSong(content, name);
    CHECK(song.length == Approx(lengths.at(name)).margin(0.06));
    int sounding = 0;
    int most = 0;
    for (const MidiEvent& event : song.events) {
      if (event.Kind() == 0x9 && event.second > 0) {
        most = std::max(most, ++sounding);
      } else if (event.Kind() == 0x8 || event.Kind() == 0x9) {
        // One song lets go of two notes twice.
        sounding = std::max(sounding - 1, 0);
      }
    }
    CHECK(most >= 8);
    // In one moment a track can start a note before another ends its own.
    CHECK(most <= 20);
  }
}
