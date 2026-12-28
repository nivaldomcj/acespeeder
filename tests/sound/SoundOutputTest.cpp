#include "MadeBytes.hpp"
#include "MadeSong.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "sound/MusicBank.hpp"
#include "sound/SoundOutput.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using ace::sound::SoundOutput;

namespace {

  // The game's 12 sounds and 8 songs by name, made up. track: the songs', one
  // note after the other unless told.
  void MakeSounds(const std::filesystem::path& data,
                  const std::vector<std::uint8_t>& track = {
                      0,
                      0x90,
                      60,
                      100,
                      100,
                      0xFF,
                      0x2F,
                      0,
                  }) {
    std::vector<std::uint8_t> wave{
        'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
    };
    ace::tests::Add32(wave, 16);
    ace::tests::Add16(wave, 1);
    ace::tests::Add16(wave, 1);
    ace::tests::Add32(wave, 22'050);
    ace::tests::Add32(wave, 22'050);
    ace::tests::Add16(wave, 1);
    ace::tests::Add16(wave, 8);
    wave.insert(wave.end(), {'d', 'a', 't', 'a', 4, 0, 0, 0, 1, 2, 3, 4});
    std::filesystem::create_directories(data / "sounds");
    for (const std::string_view name : {
             "jump",
             "explos",
             "crash",
             "select",
             "cansel",
             "raptim",
             "decide",
             "engine",
             "warn_tim",
             "warn_pow",
             "set",
         }) {
      ace::assets::WriteFile(data / "sounds" / (std::string(name) + ".wav"),
                             wave);
    }
    const auto song = ace::tests::MadeSong({track});
    std::filesystem::create_directories(data / "music");
    for (const std::string_view name : {
             "BlackJackMayol",
             "PhutaMusicA",
             "DeadendCorner",
             "PhutaMusicB",
             "MagicalParty",
             "PhutaMusicC",
             "AquaGunShoot",
             "DeepBlueMayol",
         }) {
      ace::assets::WriteFile(data / "music" / (std::string(name) + ".mid"),
                             song);
    }
  }

  void PlayABit(SoundOutput& output) {
    ace::game::TickSounds sounds;
    sounds.Start(ace::game::Sound::CURSOR);
    output.Follow(sounds, ace::game::Tune{.number = 7, .start = 1});
    output.SetMuted(true);
    output.SetPaused(true);
    output.SetPaused(false);
    SDL_Delay(50);
    output.Follow({}, std::nullopt);
  }

  // For a while, whether the output is muted and what it is told to play.
  struct Phase {
    bool isMuted = false;
    ace::game::TickSounds sounds;
    std::optional<ace::game::Tune> tune;
    std::uint32_t milliseconds = 100;
  };

  // The loudest sample that comes out of an output that goes through these.
  // SDL writes the sound into a file.
  float LoudestOf(const std::filesystem::path& data,
                  const std::vector<Phase>& phases) {
    const std::filesystem::path file = data / "heard.raw";
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "disk");
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, file.string().c_str());
    {
      SoundOutput output(data);
      for (const Phase& phase : phases) {
        output.SetMuted(phase.isMuted);
        output.Follow(phase.sounds, phase.tune);
        SDL_Delay(phase.milliseconds);
      }
    }
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    SDL_ResetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
    const std::vector<std::uint8_t> bytes = ace::assets::ReadFile(file);
    std::vector<float> samples(bytes.size() / sizeof(float));
    REQUIRE(!samples.empty());
    std::memcpy(samples.data(), bytes.data(), samples.size() * sizeof(float));
    float loudest = 0.0f;
    for (const float sample : samples) {
      loudest = std::max(loudest, std::abs(sample));
    }
    return loudest;
  }

  constexpr float SILENCE = 0.0f;
  constexpr float AUDIBLE = 0.01f;

}  // namespace

TEST_CASE("the game goes on without a sound device or a bank") {
  const ace::tests::TemporaryFolder folder("sounds");
  CHECK_THROWS_AS(SoundOutput(folder.Path()), ace::assets::DataError);
  MakeSounds(folder.Path());
  SECTION("with a device that is never heard") {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  }
  SECTION("with none") {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "no such driver");
  }
  {
    SoundOutput output(folder.Path());
    PlayABit(output);
  }
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
}

TEST_CASE("nothing is heard without the focus, and all of it again with it") {
  const ace::tests::TemporaryFolder folder("focus");
  MakeSounds(folder.Path());
  Phase heard;
  SECTION("the effects") {
    heard.sounds.LoopPowerWarning();
  }
  SECTION("the music") {
    std::filesystem::copy_file(ace::tests::BankPath(),
                               folder.Path() / "bank.sf2");
    heard.tune = {.number = 7, .start = 1};
  }
  Phase muted = heard;
  muted.isMuted = true;
  CHECK(LoudestOf(folder.Path(), {heard}) > AUDIBLE);
  CHECK(LoudestOf(folder.Path(), {muted}) == SILENCE);
  CHECK(LoudestOf(folder.Path(), {muted, heard}) > AUDIBLE);
}

TEST_CASE("what is over before the focus is back is not heard late") {
  const ace::tests::TemporaryFolder folder("late");
  // A stick on a drum's rim, and then nothing for ten seconds.
  MakeSounds(folder.Path(), {0, 0x99, 37, 100, 0x8F, 0x50, 0xFF, 0x2F, 0});
  Phase first;
  Phase after;
  SECTION("an effect") {
    first.sounds.Start(ace::game::Sound::CURSOR);
  }
  SECTION("the music's note") {
    std::filesystem::copy_file(ace::tests::BankPath(),
                               folder.Path() / "bank.sf2");
    first.tune = {.number = 7, .start = 1};
    first.milliseconds = 500;
    after.tune = first.tune;
  }
  CHECK(LoudestOf(folder.Path(), {first, after}) > AUDIBLE);
  first.isMuted = true;
  CHECK(LoudestOf(folder.Path(), {first, after}) < AUDIBLE);
}
