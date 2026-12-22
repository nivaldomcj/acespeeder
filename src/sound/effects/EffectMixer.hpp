#pragma once

#include "assets/formats/WaveFile.hpp"
#include "game/race/Sounds.hpp"

#include <array>
#include <cstddef>
#include <span>

namespace ace::sound {

  // Plays the sound effects the way the original's library and DirectSound
  // did: each has one voice, so a sound that still plays is not started
  // again, and a loop that is stopped goes on later from where it was.
  // Original: PDS.dll.
  class EffectMixer {
  public:
    static constexpr auto COUNT = static_cast<std::size_t>(game::Sound::COUNT);

    // recordings: by their game::Sound. rate: the samples a second to make.
    EffectMixer(std::array<assets::Recording, COUNT> recordings, int rate);

    // Takes up what is heard from this tick on.
    void Follow(const game::TickSounds& sounds);

    // Adds what comes next to samples that take turns, left and right.
    void AddTo(std::span<float> stereo);

  private:
    struct Voice {
      bool isPlaying = false;
      bool isLoop = false;
      // In the recording's samples, and how many of them make one of ours.
      double position = 0.0;
      double step = 1.0;
      float left = 1.0f;
      float right = 1.0f;
    };

    Voice& VoiceOf(game::Sound sound);
    void Start(game::Sound sound, bool isLoop);
    void SetPan(game::Sound sound, int pan);
    void SetRate(game::Sound sound, int samples);
    static void Add(Voice& voice, const assets::Recording& recording,
                    std::span<float> stereo);

    std::array<assets::Recording, COUNT> recordings;
    std::array<Voice, COUNT> voices;
    int rate;
  };

}  // namespace ace::sound
