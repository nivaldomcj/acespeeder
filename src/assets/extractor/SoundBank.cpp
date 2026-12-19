#include "assets/extractor/SoundBank.hpp"

#include "assets/ByteReader.hpp"
#include "assets/DataError.hpp"
#include "assets/DataFolder.hpp"
#include "assets/Files.hpp"

#include <cstddef>
#include <string_view>
#include <utility>

namespace ace::assets::extractor {

  namespace {

    bool Has(Bytes bytes, std::size_t place, std::string_view text) {
      return std::string_view(
                 // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
                 reinterpret_cast<const char*>(bytes.data()), bytes.size())
          .substr(place)
          .starts_with(text);
    }

    // The connections of one instrument's articulation: what (source,
    // control) changes what (destination), in what way and by how much.
    void PutRight(std::vector<std::uint8_t>& content, std::size_t start,
                  std::size_t size) {
      constexpr std::uint16_t VOLUME_SUSTAIN = 0x20A;
      constexpr std::uint16_t PITCH_SUSTAIN = 0x30E;
      constexpr std::uint32_t ALL = 1000;
      constexpr std::size_t CONNECTION = 12;
      ByteReader reader(Bytes(content).subspan(start, size),
                        "the sound bank's articulation");
      const std::size_t header = reader.ReadU32();
      const std::uint32_t count = reader.ReadU32();
      for (std::uint32_t i = 0; i < count; ++i) {
        reader.Seek(header + i * CONNECTION);
        const std::uint16_t source = reader.ReadU16();
        reader.ReadU16();
        const std::uint16_t destination = reader.ReadU16();
        reader.ReadU16();
        const std::size_t place = start + reader.Position();
        const std::uint32_t scale = reader.ReadU32();
        // Nobody means less than a 65,536th part of all.
        if (source == 0 &&
            (destination == VOLUME_SUSTAIN || destination == PITCH_SUSTAIN) &&
            scale > 0 && scale <= ALL) {
          content.at(place) = 0;
          content.at(place + 1) = 0;
          content.at(place + 2) = static_cast<std::uint8_t>(scale);
          content.at(place + 3) = static_cast<std::uint8_t>(scale >> 8U);
        }
      }
    }

    // The parts of a RIFF file between two places, and the parts in those.
    void PutPartsRight(std::vector<std::uint8_t>& content, std::size_t start,
                       std::size_t end) {
      constexpr std::size_t HEADER = 8;
      constexpr std::size_t KIND = 4;
      while (start + HEADER <= end) {
        ByteReader reader(content, "the sound bank");
        reader.Seek(start + KIND);
        const std::size_t size = reader.ReadU32();
        const std::size_t inside = start + HEADER;
        if (size > end - inside) {
          throw DataError("the sound bank is damaged");
        }
        if (Has(content, start, "LIST") && size >= KIND) {
          PutPartsRight(content, inside + KIND, inside + size);
        } else if (Has(content, start, "art1") || Has(content, start, "art2")) {
          PutRight(content, inside, size);
        }
        start = inside + size + size % 2;
      }
    }

  }  // namespace

  SoundBank::SoundBank(std::vector<std::uint8_t> content)
      : content(std::move(content)) {
    constexpr std::size_t HEADER = 12;
    const Bytes bytes = this->content;
    isDls =
        Has(bytes, 0, "RIFF") && bytes.size() > HEADER && Has(bytes, 8, "DLS ");
    if (isDls) {
      PutPartsRight(this->content, HEADER, this->content.size());
    } else if (!Has(bytes, 0, "RIFF") || bytes.size() <= HEADER ||
               !Has(bytes, 8, "sfbk")) {
      throw DataError("this is not a sound bank: it must be a DLS or SF2 file");
    }
  }

  const std::vector<std::uint8_t>& SoundBank::Content() const {
    return content;
  }

  void SoundBank::WriteTo(const std::filesystem::path& folder) const {
    const DataFolder data(folder);
    const std::filesystem::path banks = data.Path() / "bank";
    // The game takes whichever is there.
    std::filesystem::remove(banks / (isDls ? "bank.sf2" : "bank.dls"));
    std::filesystem::create_directories(banks);
    WriteFile(banks / (isDls ? "bank.dls" : "bank.sf2"), content);
  }

}  // namespace ace::assets::extractor
