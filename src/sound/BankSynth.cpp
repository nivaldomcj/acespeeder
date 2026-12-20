#include "sound/BankSynth.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fluidsynth.h>
#include <string>
#include <string_view>

// The reader of .dls banks, which FluidSynth has for itself alone
// (src/sfloader/fluid_dls.h). It is inside the library we build in: without
// it this doesn't link.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" fluid_sfloader_t* new_fluid_dls_loader(fluid_synth_t* synth,
                                                  fluid_settings_t* settings);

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
    const std::string content = assets::ReadTextFile(bank);
    if (!parts->synth) {
      throw assets::DataError("there is no memory for the music");
    }
    for (fluid_sfloader_t* const loader : {
             new_fluid_dls_loader(parts->synth.get(), settings),
             new_fluid_defsfloader(settings),
         }) {
      fluid_sfloader_set_callbacks(loader, &MemoryFile::Open, &MemoryFile::Read,
                                   &MemoryFile::Seek, &MemoryFile::Tell,
                                   &MemoryFile::Close);
      // The synthesizer deletes it.
      fluid_synth_add_sfloader(parts->synth.get(), loader);
    }
    if (fluid_synth_sfload(parts->synth.get(),
                           MemoryFile::NameOf(content).c_str(),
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
