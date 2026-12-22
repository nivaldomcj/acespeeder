#pragma once

#include "assets/formats/MidiFile.hpp"
#include "game/race/Sounds.hpp"
#include "sound/effects/EffectMixer.hpp"
#include "sound/music/BankSynth.hpp"
#include "sound/music/SongPlayer.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

namespace ace::sound {

  // Everything that is heard: the effects and the music, on the system's
  // sound device. Without a device, or without a sound bank for the music,
  // the game goes on without them, as the original does, and the log says
  // why.
  class SoundOutput {
  public:
    // data is the game's data folder. Throws DataError when the sounds in it
    // can't be read.
    explicit SoundOutput(const std::filesystem::path& data);
    ~SoundOutput() = default;
    // The sound's thread knows where it is.
    SoundOutput(const SoundOutput&) = delete;
    SoundOutput& operator=(const SoundOutput&) = delete;
    SoundOutput(SoundOutput&&) = delete;
    SoundOutput& operator=(SoundOutput&&) = delete;

    // Called after every tick.
    void Follow(const game::TickSounds& sounds,
                const std::optional<game::Tune>& tune);

    // The effects go quiet, though they go on, while another window has the
    // player's attention; the music doesn't.
    void SetEffectsHeard(bool isHeard);

    // Holds everything where it is, or goes on.
    void SetPaused(bool isPaused);

  private:
    struct CloseStream {
      void operator()(SDL_AudioStream* open) const {
        SDL_DestroyAudioStream(open);
      }
    };

    // Called by SDL, on a thread of its own, when the device needs more.
    static void Fill(void* self, SDL_AudioStream* device, int additional,
                     int total);
    void Mix(std::span<float> stereo);

    std::array<assets::Song, game::Tune::COUNT> songs;
    EffectMixer effects;
    // Both none without a bank.
    std::unique_ptr<BankSynth> synth;
    std::optional<SongPlayer> music;
    std::optional<game::Tune> playing;
    bool hasEffects = true;
    bool isWaiting = true;
    // None without a device. The last, so that it stops before the rest
    // goes.
    std::unique_ptr<SDL_AudioStream, CloseStream> stream;
  };

}  // namespace ace::sound
