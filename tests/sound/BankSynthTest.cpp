#include "PlayerFiles.hpp"
#include "assets/DataError.hpp"
#include "assets/extractor/SoundBank.hpp"
#include "sound/BankSynth.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <vector>

using ace::assets::MidiEvent;
using ace::sound::BankSynth;

namespace {

  constexpr int RATE = 48'000;

  // How loud a stretch of sound is, and how often it goes through 0: the
  // higher the sound, the more.
  struct Heard {
    double loudness = 0.0;
    int crossings = 0;
  };

  Heard Listen(BankSynth& synth, double seconds) {
    std::vector<float> stereo(static_cast<std::size_t>(seconds * RATE) * 2);
    synth.Render(stereo);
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

  // The system's own bank, as the build puts it into the game's data.
  class SystemBank {
  public:
    SystemBank() {
#ifdef _WIN32
      const std::filesystem::path own = "C:/Windows/System32/drivers/gm.dls";
#else
      const std::filesystem::path own =
          "/System/Library/Components/CoreAudio.component/Contents/Resources/"
          "gs_instruments.dls";
#endif
      if (!std::filesystem::exists(own)) {
        SKIP("needs the sound bank of a Mac or of Windows");
      }
      const ace::assets::extractor::SoundBank bank(ace::assets::ReadFile(own));
      ace::assets::WriteFile(Path(), bank.Content());
    }
    [[nodiscard]] std::filesystem::path Path() const {
      return folder.Path() / "bank.dls";
    }

  private:
    ace::tests::TemporaryFolder folder{"synth"};
  };

}  // namespace

TEST_CASE("a file that is no sound bank is refused") {
  const ace::tests::TemporaryFolder folder("nobank");
  ace::assets::WriteFile(folder.Path() / "bank.dls", "nothing of the kind");
  CHECK_THROWS_AS(BankSynth(folder.Path() / "bank.dls", RATE),
                  ace::assets::DataError);
  CHECK_THROWS_AS(BankSynth(folder.Path() / "gone.dls", RATE),
                  ace::assets::DataError);
}

TEST_CASE("a note that is held goes on sounding") {
  const SystemBank bank;
  BankSynth synth(bank.Path(), RATE);
  CHECK(Listen(synth, 0.1).loudness < 1.0e-4);
  // The oboe that leads one of the races' songs: with the bank as it is on
  // the Mac it dies away.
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
  const SystemBank bank;
  BankSynth synth(bank.Path(), RATE);
  // A cymbal, or the note of a guitar.
  const auto play = [&synth](bool isDrum) {
    synth.Reset();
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
