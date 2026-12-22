#include "assets/formats/WaveFile.hpp"

#include "assets/files/DataError.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace ace::assets {

  namespace {

    // Four letters, as the number they make in the file.
    constexpr std::uint32_t Tag(std::string_view letters) {
      std::uint32_t tag = 0;
      for (std::size_t i = 4; i > 0; --i) {
        tag = tag << 8U | static_cast<std::uint8_t>(letters.at(i - 1));
      }
      return tag;
    }

    std::vector<float> Samples(Bytes data, int bits) {
      std::vector<float> samples;
      if (bits == 8) {
        // From 0 to 255, with silence in the middle.
        for (const std::uint8_t value : data) {
          samples.push_back((static_cast<float>(value) - 128.0f) / 128.0f);
        }
        return samples;
      }
      ByteReader reader(data, "the samples");
      for (std::size_t i = 0; i < data.size() / 2; ++i) {
        const auto value = static_cast<std::int16_t>(reader.ReadU16());
        samples.push_back(static_cast<float>(value) / 32768.0f);
      }
      return samples;
    }

  }  // namespace

  Recording ReadWave(Bytes file, std::string_view name) {
    const auto fail = [name](const char* why) {
      return DataError(std::string(name) + ": " + why);
    };
    ByteReader reader(file, name);
    if (reader.ReadU32() != Tag("RIFF")) {
      throw fail("not a WAV file");
    }
    reader.ReadU32();
    if (reader.ReadU32() != Tag("WAVE")) {
      throw fail("not a WAV file");
    }
    Recording recording;
    int bits = 0;
    while (reader.Position() < file.size()) {
      const std::uint32_t tag = reader.ReadU32();
      const std::uint32_t size = reader.ReadU32();
      const std::size_t start = reader.Position();
      if (tag == Tag("fmt ")) {
        constexpr int PCM = 1;
        const int format = reader.ReadU16();
        const int channels = reader.ReadU16();
        recording.rate = static_cast<int>(reader.ReadU32());
        reader.ReadU32();
        reader.ReadU16();
        bits = reader.ReadU16();
        if (format != PCM || channels != 1 || recording.rate <= 0 ||
            (bits != 8 && bits != 16)) {
          throw fail("a kind of WAV file the game doesn't have");
        }
      } else if (tag == Tag("data")) {
        if (bits == 0) {
          throw fail("its samples come before their format");
        }
        recording.samples = Samples(reader.ReadBytes(size), bits);
        break;
      }
      // Each part starts at an even place.
      reader.Seek(start + size + size % 2);
    }
    if (recording.samples.empty()) {
      throw fail("it has no sound in it");
    }
    return recording;
  }

}  // namespace ace::assets
