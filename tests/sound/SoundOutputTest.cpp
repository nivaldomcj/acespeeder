#include "MadeBytes.hpp"
#include "MadeSong.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "sound/SoundOutput.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

using ace::sound::SoundOutput;

namespace {

  // The game's 12 sounds and 8 songs by name, made up.
  void MakeSounds(const std::filesystem::path& data) {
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
    const auto song =
        ace::tests::MadeSong({{0, 0x90, 60, 100, 100, 0xFF, 0x2F, 0}});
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
    output.SetEffectsHeard(false);
    output.SetPaused(true);
    output.SetPaused(false);
    SDL_Delay(50);
    output.Follow({}, std::nullopt);
  }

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
