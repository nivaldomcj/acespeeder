#pragma once

#include "assets/formats/MidiFile.hpp"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ace::sound {

  // Something that plays a song's events.
  class Instrument {
  public:
    Instrument() = default;
    virtual ~Instrument() = default;
    Instrument(const Instrument&) = delete;
    Instrument& operator=(const Instrument&) = delete;
    Instrument(Instrument&&) = delete;
    Instrument& operator=(Instrument&&) = delete;

    // As it was when it was switched on, and silent.
    virtual void Reset() = 0;
    virtual void Send(const assets::MidiEvent& event) = 0;
    // Writes the next samples, which take turns, left and right.
    virtual void Render(std::span<float> stereo) = 0;
  };

  // Plays a song on an instrument, over and over, always the whole of it.
  // Original: kbgm32.dll, which sent the events up to 10 ms late.
  class SongPlayer {
  public:
    // The instrument must outlive it. rate: the samples a second it makes.
    SongPlayer(Instrument& instrument, int rate);

    // From the beginning. The song must last as long as it is played.
    void Play(const assets::Song& next);

    // Lets go of the notes, which still die away.
    void Stop();

    void Render(std::span<float> stereo);

  private:
    static constexpr std::size_t NOTES = 128;
    static constexpr std::size_t CHANNELS = 16;

    void Send(const assets::MidiEvent& event);
    void LetGo();
    // Where a moment of the song is, in samples.
    [[nodiscard]] std::int64_t PlaceOf(double time) const;

    Instrument* instrument;
    double rate;
    const assets::Song* song = nullptr;
    std::size_t nextEvent = 0;
    std::int64_t place = 0;
    std::bitset<CHANNELS * NOTES> held;
  };

}  // namespace ace::sound
