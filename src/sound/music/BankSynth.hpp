#pragma once

#include "sound/music/SongPlayer.hpp"

#include <filesystem>
#include <memory>

namespace ace::sound {

  // Plays songs with the instruments of a sound bank, an SF2 file. The
  // synthesizer itself is FluidSynth.
  class BankSynth final : public Instrument {
  public:
    // Throws DataError when the bank can't be read.
    BankSynth(const std::filesystem::path& bank, int rate);
    ~BankSynth() override;
    BankSynth(const BankSynth&) = delete;
    BankSynth& operator=(const BankSynth&) = delete;
    BankSynth(BankSynth&&) = delete;
    BankSynth& operator=(BankSynth&&) = delete;

    void Reset() override;
    void Send(const assets::MidiEvent& event) override;
    void Render(std::span<float> stereo) override;

  private:
    struct Parts;
    std::unique_ptr<Parts> parts;
  };

}  // namespace ace::sound
