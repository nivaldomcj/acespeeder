#include "sound/effects/EffectMixer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ace::sound {

  namespace {

    // How loud a side is that loses so many hundredths of a decibel.
    float LoudnessAt(int hundredths) {
      return std::pow(10.0f, -static_cast<float>(hundredths) / 2000.0f);
    }

  }  // namespace

  EffectMixer::EffectMixer(std::array<assets::Recording, COUNT> recordings,
                           int rate)
      : recordings(std::move(recordings)), rate(rate) {
    for (std::size_t i = 0; i < COUNT; ++i) {
      SetRate(static_cast<game::Sound>(i), this->recordings.at(i).rate);
    }
  }

  void EffectMixer::Follow(const game::TickSounds& sounds) {
    using game::Sound;
    if (sounds.Starts(Sound::CRASH)) {
      SetPan(Sound::CRASH, sounds.CrashPan());
    }
    for (std::size_t i = 0; i < COUNT; ++i) {
      const auto sound = static_cast<Sound>(i);
      if (sounds.Starts(sound)) {
        Start(sound, false);
      }
    }
    if (const auto& engine = sounds.Engine()) {
      SetRate(Sound::ENGINE, engine->rate);
      SetPan(Sound::ENGINE, engine->pan);
      Start(Sound::ENGINE, true);
    } else {
      VoiceOf(Sound::ENGINE).isPlaying = false;
    }
    if (sounds.WarnsOfPower()) {
      Start(Sound::POWER_WARNING, true);
    } else {
      VoiceOf(Sound::POWER_WARNING).isPlaying = false;
    }
  }

  void EffectMixer::AddTo(std::span<float> stereo) {
    for (std::size_t i = 0; i < COUNT; ++i) {
      if (voices.at(i).isPlaying) {
        Add(voices.at(i), recordings.at(i), stereo);
      }
    }
  }

  EffectMixer::Voice& EffectMixer::VoiceOf(game::Sound sound) {
    return voices.at(static_cast<std::size_t>(sound));
  }

  void EffectMixer::Start(game::Sound sound, bool isLoop) {
    Voice& voice = VoiceOf(sound);
    voice.isPlaying = true;
    voice.isLoop = isLoop;
  }

  void EffectMixer::SetPan(game::Sound sound, int pan) {
    Voice& voice = VoiceOf(sound);
    voice.left = LoudnessAt(std::max(pan, 0));
    voice.right = LoudnessAt(std::max(-pan, 0));
  }

  void EffectMixer::SetRate(game::Sound sound, int samples) {
    VoiceOf(sound).step = static_cast<double>(samples) / rate;
  }

  void EffectMixer::Add(Voice& voice, const assets::Recording& recording,
                        std::span<float> stereo) {
    const std::vector<float>& samples = recording.samples;
    const auto size = static_cast<double>(samples.size());
    for (; stereo.size() >= 2; stereo = stereo.subspan(2)) {
      // Between two samples, or between the last one and the first of the
      // next round or the silence.
      const auto index = static_cast<std::size_t>(voice.position);
      const auto part =
          static_cast<float>(voice.position - static_cast<double>(index));
      const float now = samples.at(index);
      float next = voice.isLoop ? samples.front() : 0.0f;
      if (index + 1 < samples.size()) {
        next = samples.at(index + 1);
      }
      const float value = now + (next - now) * part;
      stereo.front() += value * voice.left;
      stereo.subspan(1).front() += value * voice.right;
      voice.position += voice.step;
      if (voice.position >= size) {
        voice.position = voice.isLoop ? std::fmod(voice.position, size) : 0.0;
        if (!voice.isLoop) {
          voice.isPlaying = false;
          return;
        }
      }
    }
  }

}  // namespace ace::sound
