#include "sound/BankSynth.hpp"

#include "assets/DataError.hpp"

#include <fluidsynth.h>
#include <string>

namespace ace::sound {

  namespace {

    struct DeleteSettings {
      void operator()(fluid_settings_t* settings) const {
        delete_fluid_settings(settings);
      }
    };
    struct DeleteSynth {
      void operator()(fluid_synth_t* synth) const {
        delete_fluid_synth(synth);
      }
    };

  }  // namespace

  struct BankSynth::Parts {
    std::unique_ptr<fluid_settings_t, DeleteSettings> settings;
    std::unique_ptr<fluid_synth_t, DeleteSynth> synth;
  };

  BankSynth::BankSynth(const std::filesystem::path& bank, int rate)
      : parts(std::make_unique<Parts>()) {
    // Next to the effects at theirs (SoundOutput): its own is 0.2.
    constexpr double GAIN = 0.4;
    // It tells the program's standard error about every small thing.
    for (const int level : {FLUID_ERR, FLUID_WARN, FLUID_INFO, FLUID_DBG}) {
      fluid_set_log_function(level, nullptr, nullptr);
    }
    parts->settings.reset(new_fluid_settings());
    fluid_settings_t* const settings = parts->settings.get();
    fluid_settings_setnum(settings, "synth.sample-rate", rate);
    fluid_settings_setnum(settings, "synth.gain", GAIN);
    // Two of the game's songs play drums on a second channel the way
    // Yamaha's synthesizers have them.
    fluid_settings_setstr(settings, "synth.midi-bank-select", "xg");
    parts->synth.reset(new_fluid_synth(settings));
    const std::u8string path = bank.u8string();
    const std::string plain(path.begin(), path.end());
    if (!parts->synth || fluid_synth_sfload(parts->synth.get(), plain.c_str(),
                                            1) == FLUID_FAILED) {
      throw assets::DataError(bank.string() + " is not a sound bank");
    }
  }

  BankSynth::~BankSynth() = default;

  void BankSynth::Reset() {
    fluid_synth_system_reset(parts->synth.get());
  }

  void BankSynth::Send(const assets::MidiEvent& event) {
    fluid_synth_t* const synth = parts->synth.get();
    const int channel = event.Channel();
    switch (event.Kind()) {
      case 0x8:
        fluid_synth_noteoff(synth, channel, event.first);
        break;
      case 0x9:
        // With no force behind it, it lets go.
        fluid_synth_noteon(synth, channel, event.first, event.second);
        break;
      case 0xA:
        fluid_synth_key_pressure(synth, channel, event.first, event.second);
        break;
      case 0xB:
        fluid_synth_cc(synth, channel, event.first, event.second);
        break;
      case 0xC:
        fluid_synth_program_change(synth, channel, event.first);
        break;
      case 0xD:
        fluid_synth_channel_pressure(synth, channel, event.first);
        break;
      case 0xE:
        fluid_synth_pitch_bend(synth, channel,
                               event.first + event.second * 128);
        break;
      default:
        break;
    }
  }

  void BankSynth::Render(std::span<float> stereo) {
    fluid_synth_write_float(parts->synth.get(),
                            static_cast<int>(stereo.size() / 2), stereo.data(),
                            0, 2, stereo.data(), 1, 2);
  }

}  // namespace ace::sound
