#include "sound/SoundOutput.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "assets/WaveFile.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <system_error>
#include <vector>

namespace ace::sound {

  namespace {

    constexpr int RATE = 48'000;

    // Mixed in one go, both sides counted.
    constexpr std::size_t MOST = 1024;

    // Room for several at once, next to the music (BankSynth).
    constexpr float EFFECTS_LOUDNESS = 0.6f;

    // Keeps SDL's thread out for as long as it is there: SDL holds the same
    // lock while it calls Fill. Without a stream it does nothing.
    class Lock {
    public:
      explicit Lock(SDL_AudioStream* stream) : stream(stream) {
        SDL_LockAudioStream(stream);
      }
      ~Lock() {
        SDL_UnlockAudioStream(stream);
      }
      Lock(const Lock&) = delete;
      Lock& operator=(const Lock&) = delete;
      Lock(Lock&&) = delete;
      Lock& operator=(Lock&&) = delete;

    private:
      SDL_AudioStream* stream;
    };

    // In the order of game::Sound.
    std::array<assets::Recording, EffectMixer::COUNT> ReadRecordings(
        const std::filesystem::path& folder) {
      constexpr std::array<std::string_view, EffectMixer::COUNT> NAMES{
          "jump.wav",     "explos.wav",   "crash.wav",  "select.wav",
          "cansel.wav",   "raptim.wav",   "decide.wav", "engine.wav",
          "warn_tim.wav", "warn_pow.wav", "set.wav",
      };
      std::array<assets::Recording, EffectMixer::COUNT> recordings;
      for (std::size_t i = 0; i < NAMES.size(); ++i) {
        recordings.at(i) = assets::ReadWave(
            assets::ReadFile(folder / NAMES.at(i)), NAMES.at(i));
      }
      return recordings;
    }

    // By the number of their game::Tune.
    std::array<assets::Song, game::Tune::COUNT> ReadSongs(
        const std::filesystem::path& folder) {
      constexpr std::array<std::string_view, game::Tune::COUNT> NAMES{
          "BlackJackMayol.mid", "PhutaMusicA.mid",   "DeadendCorner.mid",
          "PhutaMusicB.mid",    "MagicalParty.mid",  "PhutaMusicC.mid",
          "AquaGunShoot.mid",   "DeepBlueMayol.mid",
      };
      std::array<assets::Song, game::Tune::COUNT> songs;
      for (std::size_t i = 0; i < NAMES.size(); ++i) {
        songs.at(i) = assets::ReadSong(assets::ReadFile(folder / NAMES.at(i)),
                                       NAMES.at(i));
      }
      return songs;
    }

    std::unique_ptr<BankSynth> LoadBank(const std::filesystem::path& folder) {
      for (const char* const name : {"bank.dls", "bank.sf2"}) {
        std::error_code ignored;
        if (!std::filesystem::exists(folder / name, ignored)) {
          continue;
        }
        try {
          return std::make_unique<BankSynth>(folder / name, RATE);
        } catch (const assets::DataError& error) {
          SDL_Log("No music: %s", error.what());
          return nullptr;
        }
      }
      SDL_Log("No music: the game's data has no sound bank");
      return nullptr;
    }

  }  // namespace

  SoundOutput::SoundOutput(const std::filesystem::path& data)
      : songs(ReadSongs(data / "music")),
        effects(ReadRecordings(data / "sounds"), RATE),
        synth(LoadBank(data / "bank")) {
    if (synth) {
      music.emplace(*synth, RATE);
    }
    // A sound follows its tick by a hundredth of a second and a bit.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    // On iPhones and iPads: the silent switch counts, and what the player
    // listens to already goes on.
    SDL_SetHint(SDL_HINT_AUDIO_CATEGORY, "ambient");
    constexpr SDL_AudioSpec SPEC{
        .format = SDL_AUDIO_F32,
        .channels = 2,
        .freq = RATE,
    };
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      SDL_Log("No sound: %s", SDL_GetError());
      return;
    }
    stream.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                           &SPEC, &SoundOutput::Fill, this));
    if (!stream) {
      SDL_Log("No sound: %s", SDL_GetError());
    }
    SetPaused(false);
  }

  void SoundOutput::Follow(const game::TickSounds& sounds,
                           const std::optional<game::Tune>& tune) {
    const assets::Song* const song =
        tune ? &songs.at(static_cast<std::size_t>(tune->number)) : nullptr;
    const Lock lock(stream.get());
    effects.Follow(sounds);
    if (music && tune != playing) {
      if (song != nullptr) {
        music->Play(*song);
      } else {
        music->Stop();
      }
    }
    playing = tune;
  }

  void SoundOutput::SetEffectsHeard(bool isHeard) {
    if (isHeard == hasEffects) {
      return;
    }
    const Lock lock(stream.get());
    hasEffects = isHeard;
  }

  void SoundOutput::SetPaused(bool isPaused) {
    if (!stream || isPaused == isWaiting) {
      return;
    }
    isWaiting = isPaused;
    if (!(isPaused ? SDL_PauseAudioStreamDevice(stream.get())
                   : SDL_ResumeAudioStreamDevice(stream.get()))) {
      SDL_Log("The sound: %s", SDL_GetError());
    }
  }

  void SoundOutput::Fill(void* self, SDL_AudioStream* device, int additional,
                         int /*total*/) {
    std::array<float, MOST> stereo{};
    auto left =
        static_cast<std::size_t>(std::max(additional, 0)) / sizeof(float);
    while (left > 0) {
      // Whole pairs.
      const std::size_t count = std::min((left + 1) / 2 * 2, MOST);
      const auto samples = std::span(stereo).first(count);
      static_cast<SoundOutput*>(self)->Mix(samples);
      SDL_PutAudioStreamData(device, samples.data(),
                             static_cast<int>(samples.size_bytes()));
      left -= std::min(left, count);
    }
  }

  void SoundOutput::Mix(std::span<float> stereo) {
    std::ranges::fill(stereo, 0.0f);
    effects.AddTo(stereo);
    const float loudness = hasEffects ? EFFECTS_LOUDNESS : 0.0f;
    for (float& sample : stereo) {
      sample *= loudness;
    }
    if (!music) {
      return;
    }
    std::array<float, MOST> song{};
    const auto samples = std::span(song).first(stereo.size());
    music->Render(samples);
    std::ranges::transform(stereo, samples, stereo.begin(),
                           [](float effect, float note) {
                             return std::clamp(effect + note, -1.0f, 1.0f);
                           });
  }

}  // namespace ace::sound
