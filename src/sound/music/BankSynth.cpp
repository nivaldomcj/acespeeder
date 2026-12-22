#include "sound/music/BankSynth.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "sound/music/InstrumentLoudness.hpp"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fluidsynth.h>
#include <string>
#include <string_view>
#include <vector>

namespace ace::sound {

  namespace {

    // FluidSynth can make a voice quieter than the bank has it, not always
    // louder. So all is this much louder, in decibels, and each note is then
    // made quieter: more than any correction.
    constexpr float HEADROOM = 8.0f;

    constexpr std::size_t CHANNELS = 16;
    constexpr std::size_t NOTES = 128;

    // Which of all the channels' notes an event is about.
    std::size_t NoteOf(const assets::MidiEvent& event) {
      return static_cast<std::size_t>(event.Channel()) * NOTES + event.first;
    }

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

    // A file in memory, read in the way FluidSynth asks for it: its bank may
    // be inside an app, where no path leads.
    class MemoryFile {
    public:
      explicit MemoryFile(std::string_view content) : content(content) {}

      // A name is all that FluidSynth hands on. Its manual has the address in
      // it, as here.
      static std::string NameOf(const std::string& content) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return std::to_string(reinterpret_cast<std::uintptr_t>(&content));
      }

      static void* Open(const char* name) {
        const auto address =
            static_cast<std::uintptr_t>(std::strtoull(name, nullptr, 10));
        // NOLINTNEXTLINE(*-reinterpret-cast, performance-no-int-to-ptr)
        const auto* const content = reinterpret_cast<std::string*>(address);
        // Until Close.
        return std::make_unique<MemoryFile>(*content).release();
      }

      static int Read(void* to, fluid_long_long_t count, void* handle) {
        MemoryFile& file = *static_cast<MemoryFile*>(handle);
        if (count < 0 || count > file.Size() - file.place) {
          return FLUID_FAILED;
        }
        file.content.copy(static_cast<char*>(to),
                          static_cast<std::size_t>(count),
                          static_cast<std::size_t>(file.place));
        file.place += count;
        return FLUID_OK;
      }

      static int Seek(void* handle, fluid_long_long_t offset, int origin) {
        MemoryFile& file = *static_cast<MemoryFile*>(handle);
        if (origin == SEEK_CUR) {
          offset += file.place;
        } else if (origin == SEEK_END) {
          offset += file.Size();
        }
        if (offset < 0 || offset > file.Size()) {
          return FLUID_FAILED;
        }
        file.place = offset;
        return FLUID_OK;
      }

      static fluid_long_long_t Tell(void* handle) {
        return static_cast<MemoryFile*>(handle)->place;
      }

      static int Close(void* handle) {
        const std::unique_ptr<MemoryFile> file(
            static_cast<MemoryFile*>(handle));
        return FLUID_OK;
      }

    private:
      [[nodiscard]] fluid_long_long_t Size() const {
        return static_cast<fluid_long_long_t>(content.size());
      }

      std::string_view content;
      fluid_long_long_t place = 0;
    };

  }  // namespace

  struct BankSynth::Parts {
    std::unique_ptr<fluid_settings_t, DeleteSettings> settings;
    std::unique_ptr<fluid_synth_t, DeleteSynth> synth;
    // Room for all that can sound at once.
    std::vector<fluid_voice_t*> voices;
    // The number that the next note's voices get, or a later one.
    unsigned nextVoice = 0;
    // The notes struck since the last sound was made and not let go of.
    std::bitset<CHANNELS * NOTES> justStruck;

    // Whether the note may sound: one of the songs strikes most of its drums
    // twice at the same moment, which Windows XP's synthesizer plays as one.
    bool Strike(const assets::MidiEvent& event);
    // Makes the note that was just struck as loud as it is meant to be.
    void CorrectNote(int channel, int key);
  };

  bool BankSynth::Parts::Strike(const assets::MidiEvent& event) {
    const std::size_t note = NoteOf(event);
    const bool isAgain = event.second > 0 && justStruck.test(note);
    justStruck.set(note, event.second > 0);
    return !isAgain;
  }

  void BankSynth::Parts::CorrectNote(int channel, int key) {
    constexpr int DRUM_KITS = 128;
    fluid_preset_t* const preset =
        fluid_synth_get_channel_preset(synth.get(), channel);
    if (preset == nullptr) {
      return;
    }
    const int program = fluid_preset_get_num(preset);
    const float correction = fluid_preset_get_banknum(preset) == DRUM_KITS
                                 ? DrumCorrection(program, key)
                                 : InstrumentCorrection(program);
    // In hundredths of a bel, and the other way round.
    const float quieter = (HEADROOM - correction) * 10.0f;
    std::ranges::fill(voices, nullptr);
    fluid_synth_get_voicelist(synth.get(), voices.data(),
                              static_cast<int>(voices.size()), -1);
    const unsigned firstNew = nextVoice;
    for (fluid_voice_t* const voice : voices) {
      if (voice == nullptr) {
        break;
      }
      const unsigned number = fluid_voice_get_id(voice);
      if (number >= firstNew) {
        fluid_voice_gen_incr(voice, GEN_ATTENUATION, quieter);
        fluid_voice_update_param(voice, GEN_ATTENUATION);
        nextVoice = std::max(nextVoice, number + 1);
      }
    }
    // What was changed waits in a queue, which FluidSynth empties at the end
    // of every call for the whole synthesizer (its fluid_synth_api_exit), so
    // any will do: without one the note would begin uncorrected.
    fluid_synth_get_polyphony(synth.get());
  }

  BankSynth::BankSynth(const std::filesystem::path& bank, int rate)
      : parts(std::make_unique<Parts>()) {
    // Next to the effects at theirs (SoundOutput): its own is 0.2.
    constexpr double GAIN = 0.4;
    const std::string content = assets::ReadTextFile(bank);
    // It tells the program's standard error about every small thing.
    for (const int level : {FLUID_ERR, FLUID_WARN, FLUID_INFO, FLUID_DBG}) {
      fluid_set_log_function(level, nullptr, nullptr);
    }
    parts->settings.reset(new_fluid_settings());
    fluid_settings_t* const settings = parts->settings.get();
    fluid_settings_setnum(settings, "synth.sample-rate", rate);
    fluid_settings_setnum(settings, "synth.gain",
                          GAIN * std::pow(10.0, HEADROOM / 20.0));
    // Two of the game's songs play drums on a second channel the way
    // Yamaha's synthesizers have them.
    fluid_settings_setstr(settings, "synth.midi-bank-select", "xg");
    parts->synth.reset(new_fluid_synth(settings));
    if (!parts->synth) {
      throw assets::DataError("there is no memory for the music");
    }
    parts->voices.resize(static_cast<std::size_t>(
        fluid_synth_get_polyphony(parts->synth.get())));
    fluid_sfloader_t* const loader = new_fluid_defsfloader(settings);
    fluid_sfloader_set_callbacks(loader, &MemoryFile::Open, &MemoryFile::Read,
                                 &MemoryFile::Seek, &MemoryFile::Tell,
                                 &MemoryFile::Close);
    // The synthesizer deletes it.
    fluid_synth_add_sfloader(parts->synth.get(), loader);
    if (fluid_synth_sfload(parts->synth.get(),
                           MemoryFile::NameOf(content).c_str(),
                           1) == FLUID_FAILED) {
      throw assets::DataError(bank.string() + " is not a sound bank");
    }
  }

  BankSynth::~BankSynth() = default;

  void BankSynth::Reset() {
    parts->justStruck.reset();
    fluid_synth_system_reset(parts->synth.get());
  }

  void BankSynth::Send(const assets::MidiEvent& event) {
    fluid_synth_t* const synth = parts->synth.get();
    const int channel = event.Channel();
    switch (event.Kind()) {
      case 0x8:
        parts->justStruck.reset(NoteOf(event));
        fluid_synth_noteoff(synth, channel, event.first);
        break;
      case 0x9:
        if (!parts->Strike(event)) {
          break;
        }
        // With no force behind it, it lets go.
        fluid_synth_noteon(synth, channel, event.first, event.second);
        parts->CorrectNote(channel, event.first);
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
    if (!stereo.empty()) {
      parts->justStruck.reset();
    }
    fluid_synth_write_float(parts->synth.get(),
                            static_cast<int>(stereo.size() / 2), stereo.data(),
                            0, 2, stereo.data(), 1, 2);
  }

}  // namespace ace::sound
