#include "sound/effects/EffectMixer.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <vector>

using ace::assets::Recording;
using ace::game::CarState;
using ace::game::Sound;
using ace::game::TickSounds;
using ace::sound::EffectMixer;
using Catch::Approx;

namespace {

  constexpr int RATE = 1000;

  // Every sound is made of its own number, plus one: so many samples, as
  // many a second as the mixer makes; the engine's go up.
  EffectMixer MadeMixer() {
    std::array<Recording, EffectMixer::COUNT> recordings;
    for (std::size_t i = 0; i < recordings.size(); ++i) {
      recordings.at(i) = {
          .rate = RATE,
          .samples = std::vector(4, static_cast<float>(i + 1)),
      };
    }
    recordings.at(static_cast<std::size_t>(Sound::ENGINE)).samples = {
        0.0f,
        1.0f,
        2.0f,
        3.0f,
    };
    return {recordings, RATE};
  }

  // The next samples of one side.
  std::vector<float> Next(EffectMixer& mixer, std::size_t count,
                          std::size_t side = 0) {
    std::vector<float> stereo(count * 2, 0.0f);
    mixer.AddTo(stereo);
    std::vector<float> samples;
    for (std::size_t i = side; i < stereo.size(); i += 2) {
      samples.push_back(stereo.at(i));
    }
    return samples;
  }

  TickSounds Only(Sound sound) {
    TickSounds sounds;
    sounds.Start(sound);
    return sounds;
  }

  TickSounds Engine(float thrust, float steering = 0.0f) {
    CarState car;
    car.thrust = thrust;
    car.steering = steering;
    TickSounds sounds;
    sounds.LoopEngine(car);
    return sounds;
  }

  constexpr float CURSOR = static_cast<float>(Sound::CURSOR) + 1.0f;
  constexpr float LAP = static_cast<float>(Sound::LAP) + 1.0f;

}  // namespace

TEST_CASE("a sound plays once, and again from its beginning") {
  EffectMixer mixer = MadeMixer();
  CHECK(Next(mixer, 2) == std::vector{0.0f, 0.0f});
  mixer.Follow(Only(Sound::CURSOR));
  const std::vector<float> once = Next(mixer, 6);
  CHECK(once.front() == CURSOR);
  CHECK(once.at(2) == CURSOR);
  CHECK(once.at(4) == 0.0f);
  mixer.Follow(Only(Sound::CURSOR));
  CHECK(Next(mixer, 1).front() == CURSOR);
}

TEST_CASE("a sound that still plays is not started again, others add to it") {
  EffectMixer mixer = MadeMixer();
  mixer.Follow(Only(Sound::CURSOR));
  Next(mixer, 2);
  mixer.Follow(Only(Sound::CURSOR));
  mixer.Follow(Only(Sound::LAP));
  // The cursor's last two samples, and the lap's first.
  const std::vector<float> both = Next(mixer, 4);
  CHECK(both.at(0) == CURSOR + LAP);
  CHECK(both.at(2) == LAP);
}

TEST_CASE("a loop goes round, and after a stop on from where it was") {
  EffectMixer mixer = MadeMixer();
  // 3,000 + 20,000 times the thrust: 1,000 a second.
  mixer.Follow(Engine(-0.1f));
  // It takes its samples as they are.
  CHECK(Next(mixer, 6) == std::vector{0.0f, 1.0f, 2.0f, 3.0f, 0.0f, 1.0f});
  mixer.Follow({});
  CHECK(Next(mixer, 2) == std::vector{0.0f, 0.0f});
  mixer.Follow(Engine(-0.1f));
  CHECK(Next(mixer, 2) == std::vector{2.0f, 3.0f});
}

TEST_CASE("the engine's samples go by faster with more thrust") {
  EffectMixer mixer = MadeMixer();
  // 1,500 a second: one and a half samples at a time.
  mixer.Follow(Engine(-0.075f));
  const std::vector<float> samples = Next(mixer, 3);
  CHECK(samples.at(0) == 0.0f);
  CHECK(samples.at(1) == Approx(1.5f));
  CHECK(samples.at(2) == Approx(3.0f));
}

TEST_CASE("a pan takes loudness away from the other side") {
  EffectMixer mixer = MadeMixer();
  TickSounds sounds;
  // 20 dB to the right.
  sounds.StartCrash(2000);
  mixer.Follow(sounds);
  const float left = Next(mixer, 1, 0).front();
  const float right = Next(mixer, 1, 1).front();
  CHECK(right == static_cast<float>(Sound::CRASH) + 1.0f);
  CHECK(left == Approx(right / 10.0f));
  Next(mixer, 4);
  // And the next one to the left.
  sounds.StartCrash(-2000);
  mixer.Follow(sounds);
  CHECK(Next(mixer, 1, 0).front() > Next(mixer, 1, 1).front());
}
