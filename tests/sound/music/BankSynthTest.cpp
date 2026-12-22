#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "sound/LoudnessMeter.hpp"
#include "sound/music/BankSynth.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <tuple>
#include <vector>

using ace::assets::MidiEvent;
using ace::sound::BankSynth;
using ace::tests::LoudnessMeter;

namespace {

  constexpr int RATE = 48'000;

  // The build downloads it.
  std::filesystem::path BankPath() {
    return ace::tests::LocalPath(".cache/downloads/GeneralUser-GS-2.0.3.sf2");
  }

  std::vector<float> Render(BankSynth& synth, double seconds) {
    std::vector<float> stereo(static_cast<std::size_t>(seconds * RATE) * 2);
    synth.Render(stereo);
    return stereo;
  }

  // How loud a stretch of sound is, and how often it goes through 0: the
  // higher the sound, the more.
  struct Heard {
    double loudness = 0.0;
    int crossings = 0;
  };

  Heard Listen(BankSynth& synth, double seconds) {
    const std::vector<float> stereo = Render(synth, seconds);
    Heard heard;
    for (std::size_t i = 0; i < stereo.size(); i += 2) {
      heard.loudness += double{stereo.at(i)} * stereo.at(i);
      if (i > 0 && (stereo.at(i) > 0.0f) != (stereo.at(i - 2) > 0.0f)) {
        ++heard.crossings;
      }
    }
    const std::size_t count = stereo.size() / 2;
    heard.loudness = std::sqrt(heard.loudness / static_cast<double>(count));
    return heard;
  }

  // A note, of a drum kit or of any other instrument.
  struct Note {
    bool isDrum = false;
    std::uint8_t program = 0;
    std::uint8_t key = 0;
  };

  MidiEvent EventOf(unsigned kind, const Note& note) {
    const unsigned channel = note.isDrum ? 9 : 0;
    return {
        .status = static_cast<std::uint8_t>(kind << 4U | channel),
        .first = note.key,
    };
  }

  void Strike(BankSynth& synth, const Note& note) {
    MidiEvent program = EventOf(0xC, note);
    program.first = note.program;
    synth.Send(program);
    MidiEvent strike = EventOf(0x9, note);
    strike.second = 100;
    synth.Send(strike);
  }

  void LetGo(BankSynth& synth, const Note& note) {
    synth.Send(EventOf(0x8, note));
  }

  // How loud it is in its first second, in decibels, held for as long as the
  // songs hold theirs: they only tap the drums.
  double LevelOf(const std::filesystem::path& bank, const Note& note) {
    const double held = note.isDrum ? 0.01 : 0.2;
    BankSynth synth(bank, RATE);
    LoudnessMeter meter;
    Strike(synth, note);
    meter.Add(Render(synth, held));
    LetGo(synth, note);
    meter.Add(Render(synth, 1.0 - held));
    return meter.Level();
  }

}  // namespace

TEST_CASE("a file that is no sound bank is refused") {
  const ace::tests::TemporaryFolder folder("nobank");
  ace::assets::WriteFile(folder.Path() / "bank.sf2", "nothing of the kind");
  CHECK_THROWS_AS(BankSynth(folder.Path() / "bank.sf2", RATE),
                  ace::assets::DataError);
  CHECK_THROWS_AS(BankSynth(folder.Path() / "gone.sf2", RATE),
                  ace::assets::DataError);
}

TEST_CASE("a note that is held goes on sounding") {
  BankSynth synth(BankPath(), RATE);
  CHECK(Listen(synth, 0.1).loudness < 1.0e-4);
  // The oboe that leads one of the races' songs.
  synth.Send({.status = 0xC0, .first = 68});
  synth.Send({.status = 0x90, .first = 72, .second = 100});
  Listen(synth, 0.5);
  const double soon = Listen(synth, 0.5).loudness;
  Listen(synth, 4.0);
  const double late = Listen(synth, 0.5).loudness;
  CHECK(soon > 0.005);
  CHECK(late > soon * 0.7);
  synth.Send({.status = 0x80, .first = 72});
  Listen(synth, 3.0);
  CHECK(Listen(synth, 0.1).loudness < soon * 0.05);
}

TEST_CASE("drums play on a second channel, the way two songs ask for") {
  // A cymbal, or the note of a guitar.
  const auto play = [bank = BankPath()](bool isDrum) {
    BankSynth synth(bank, RATE);
    if (isDrum) {
      synth.Send({.status = 0xB8, .first = 0, .second = 127});
    }
    synth.Send({.status = 0xC8, .first = 24});
    synth.Send({.status = 0x98, .first = 42, .second = 120});
    return Listen(synth, 0.05);
  };
  const Heard guitar = play(false);
  const Heard cymbal = play(true);
  CHECK(cymbal.loudness > 0.0005);
  CHECK(cymbal.crossings > 5 * guitar.crossings);
}

// How loud the 81 instruments and drums of the game's songs are, as they
// were found right by ear, playing, on 2026-12-22. Then each part of the songs
// was within 2 dB of Windows XP's synthesizer, 0.3 on average. Where another
// version of the bank or of FluidSynth differs, the difference goes into
// InstrumentLoudness.cpp.
TEST_CASE("every instrument of the songs is as loud as approved") {
  using Approved = std::tuple<int, int, double>;
  // The program, the note the songs play most, and its level.
  constexpr auto INSTRUMENTS = std::to_array<Approved>({
      {0, 59, -38.8},  {2, 74, -34.5},   {7, 47, -36.8},   {10, 72, -32.7},
      {19, 64, -38.3}, {27, 55, -36.5},  {29, 52, -35.3},  {33, 45, -37.6},
      {34, 36, -35.6}, {35, 40, -36.5},  {36, 38, -40.8},  {38, 38, -36.5},
      {40, 77, -30.8}, {41, 79, -27.8},  {42, 53, -35.9},  {43, 41, -36.0},
      {50, 81, -37.6}, {57, 65, -35.2},  {58, 53, -34.4},  {65, 60, -37.7},
      {68, 71, -34.7}, {80, 64, -34.6},  {81, 69, -32.1},  {86, 60, -30.7},
      {87, 40, -31.5}, {89, 64, -46.0},  {90, 71, -34.5},  {91, 64, -30.4},
      {96, 76, -29.2}, {104, 66, -32.1}, {113, 72, -39.4}, {116, 50, -35.0},
  });
  // The kit, the drum and its level.
  constexpr auto DRUMS = std::to_array<Approved>({
      {0, 34, -39.8},  {0, 35, -38.2},  {0, 36, -35.4},  {0, 38, -34.9},
      {0, 39, -37.7},  {0, 40, -34.2},  {0, 42, -44.7},  {0, 43, -38.1},
      {0, 44, -49.2},  {0, 45, -37.8},  {0, 46, -35.1},  {0, 47, -38.7},
      {0, 48, -39.8},  {0, 49, -33.4},  {0, 50, -38.9},  {0, 51, -43.7},
      {0, 52, -31.9},  {0, 54, -39.7},  {0, 55, -40.0},  {0, 57, -34.4},
      {0, 59, -43.9},  {16, 31, -36.4}, {16, 36, -34.8}, {16, 42, -45.5},
      {16, 43, -41.8}, {16, 45, -42.2}, {16, 46, -35.4}, {16, 47, -42.3},
      {16, 49, -31.7}, {16, 50, -42.1}, {16, 51, -43.6}, {24, 42, -45.8},
      {24, 46, -36.1}, {24, 49, -32.3}, {24, 51, -44.4}, {24, 57, -34.0},
      {25, 33, -44.4}, {25, 36, -38.1}, {25, 40, -36.0}, {25, 42, -45.9},
      {25, 49, -33.6}, {25, 54, -41.2}, {25, 55, -40.6}, {25, 57, -34.1},
      {25, 60, -44.6}, {25, 62, -40.8}, {25, 78, -36.0}, {25, 79, -38.8},
      {25, 82, -42.4},
  });
  const auto check = [bank = BankPath()](bool isDrum,
                                         const Approved& approved) {
    const auto& [program, key, level] = approved;
    CAPTURE(isDrum, program, key);
    CHECK_THAT(LevelOf(bank, {.isDrum = isDrum,
                              .program = static_cast<std::uint8_t>(program),
                              .key = static_cast<std::uint8_t>(key)}),
               Catch::Matchers::WithinAbs(level, 0.3));
  };
  for (const Approved& approved : INSTRUMENTS) {
    check(false, approved);
  }
  for (const Approved& approved : DRUMS) {
    check(true, approved);
  }
}

TEST_CASE("a note's loudness is corrected once, as it begins") {
  constexpr Note CRASH{.isDrum = true, .program = 0, .key = 49};
  constexpr Note OPEN_HI_HAT{.isDrum = true, .program = 0, .key = 46};
  // The kit has nothing there, though some songs strike it.
  constexpr Note NOTHING{.isDrum = true, .program = 0, .key = 13};
  const std::filesystem::path bank = BankPath();
  // What is heard after the crash, when something is done as it rings.
  const auto listen = [&](const auto& act) {
    BankSynth synth(bank, RATE);
    Strike(synth, CRASH);
    Render(synth, 0.1);
    act(synth);
    return Render(synth, 0.5);
  };
  const std::vector<float> alone = listen([](BankSynth&) {});

  SECTION("a strike without force lets go of it, no more") {
    const std::vector<float> released =
        listen([&](BankSynth& synth) { LetGo(synth, CRASH); });
    CHECK(released != alone);
    CHECK(listen([&](BankSynth& synth) { synth.Send(EventOf(0x9, CRASH)); }) ==
          released);
  }
  SECTION("a strike that sounds nothing leaves it as it is") {
    CHECK(listen([&](BankSynth& synth) { Strike(synth, NOTHING); }) == alone);
  }
  SECTION("so does another note") {
    const std::vector<float> both =
        listen([&](BankSynth& synth) { Strike(synth, OPEN_HI_HAT); });
    BankSynth synth(bank, RATE);
    Render(synth, 0.1);
    Strike(synth, OPEN_HI_HAT);
    const std::vector<float> other = Render(synth, 0.5);
    float apart = 0.0f;
    for (std::size_t i = 0; i < both.size(); ++i) {
      apart = std::max(apart, std::abs(both.at(i) - alone.at(i) - other.at(i)));
    }
    CHECK(std::ranges::max(alone) > 0.01f);
    CHECK(apart < 1.0e-5f);
  }
}

TEST_CASE("a drum struck twice at once sounds once") {
  constexpr Note TOM{.isDrum = true, .program = 0, .key = 45};
  constexpr Note OTHER_TOM{.isDrum = true, .program = 0, .key = 50};
  const std::filesystem::path bank = BankPath();
  // What is heard once these have been struck and let go of.
  const auto listen = [&bank](const std::vector<Note>& notes) {
    BankSynth synth(bank, RATE);
    for (const Note& note : notes) {
      Strike(synth, note);
    }
    for (const Note& note : notes) {
      LetGo(synth, note);
    }
    return Render(synth, 0.5);
  };
  CHECK(listen({TOM, TOM}) == listen({TOM}));
  CHECK(listen({TOM, OTHER_TOM}) != listen({TOM}));

  // One after the other, however soon, is two strikes.
  BankSynth synth(bank, RATE);
  Strike(synth, TOM);
  LetGo(synth, TOM);
  Strike(synth, TOM);
  LetGo(synth, TOM);
  CHECK(Render(synth, 0.5) != listen({TOM}));
}

TEST_CASE("after a reset the synthesizer plays as if it were new") {
  constexpr Note TOM{.isDrum = true, .program = 0, .key = 45};
  const std::filesystem::path bank = BankPath();
  // How loud the drum is after this.
  const auto listen = [&](const auto& act) {
    BankSynth synth(bank, RATE);
    act(synth);
    Strike(synth, TOM);
    LoudnessMeter meter;
    meter.Add(Render(synth, 0.5));
    return meter.Level();
  };
  const double asNew = listen([](BankSynth&) {});
  const double atOnce = listen([&](BankSynth& synth) {
    Strike(synth, TOM);
    synth.Reset();
  });
  const double later = listen([&](BankSynth& synth) {
    Strike(synth, TOM);
    Render(synth, 1.0);
    synth.Reset();
  });
  CHECK_THAT(atOnce, Catch::Matchers::WithinAbs(asNew, 0.1));
  CHECK_THAT(later, Catch::Matchers::WithinAbs(asNew, 0.1));
}
