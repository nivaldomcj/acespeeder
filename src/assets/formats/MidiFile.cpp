#include "assets/formats/MidiFile.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

namespace ace::assets {

  namespace {

    constexpr std::uint8_t META = 0xFF;

    // An event, or a change of tempo, by the file's own clock.
    struct Entry {
      std::uint64_t tick = 0;
      // Microseconds for a quarter note; 0 in an event.
      std::uint32_t tempo = 0;
      MidiEvent event;
    };

    struct Tracks {
      std::vector<Entry> entries;
      std::uint64_t end = 0;
    };

    // The file's numbers have their highest byte first.
    std::uint32_t ReadBig(ByteReader& reader, int bytes) {
      std::uint32_t value = 0;
      for (int i = 0; i < bytes; ++i) {
        value = value << 8U | reader.ReadU8();
      }
      return value;
    }

    // Seven bits a byte, as many bytes as it takes, at most four.
    std::uint32_t ReadLength(ByteReader& reader, std::string_view name) {
      std::uint32_t value = 0;
      for (int i = 0; i < 4; ++i) {
        const std::uint8_t byte = reader.ReadU8();
        value = value << 7U | (byte & 0x7FU);
        if (byte < 0x80) {
          return value;
        }
      }
      throw DataError(std::string(name) + ": a number in it has no end");
    }

    // One track, added to the others.
    void ReadTrack(Bytes track, std::string_view name, Tracks& tracks) {
      constexpr std::uint8_t END_OF_TRACK = 0x2F;
      constexpr std::uint8_t TEMPO = 0x51;
      ByteReader reader(track, name);
      std::uint64_t tick = 0;
      std::uint8_t status = 0;
      while (reader.Position() < track.size()) {
        tick += ReadLength(reader, name);
        std::uint8_t byte = reader.ReadU8();
        if (byte == META) {
          const std::uint8_t kind = reader.ReadU8();
          const Bytes content = reader.ReadBytes(ReadLength(reader, name));
          if (kind == END_OF_TRACK) {
            break;
          }
          if (kind == TEMPO && content.size() == 3) {
            ByteReader tempo(content, name);
            tracks.entries.push_back(
                {.tick = tick, .tempo = ReadBig(tempo, 3)});
          }
          continue;
        }
        if (byte == 0xF0 || byte == 0xF7) {
          reader.ReadBytes(ReadLength(reader, name));
          continue;
        }
        // Without a status of its own, an event takes the last one's.
        const bool hasStatus = byte >= 0x80;
        if (hasStatus) {
          status = byte;
        }
        if (status < 0x80 || status >= 0xF0) {
          throw DataError(std::string(name) + ": an event in it is damaged");
        }
        if (hasStatus) {
          byte = reader.ReadU8();
        }
        MidiEvent event{.status = status, .first = byte};
        // Programs and a channel's pressure have only one value.
        if (event.Kind() != 0xC && event.Kind() != 0xD) {
          event.second = reader.ReadU8();
        }
        if (event.first >= 0x80) {
          throw DataError(std::string(name) + ": an event in it is damaged");
        }
        // Four of the game's songs ask for a volume above the loudest, 127.
        event.second = std::min<std::uint8_t>(event.second, 0x7F);
        tracks.entries.push_back({.tick = tick, .event = event});
      }
      tracks.end = std::max(tracks.end, tick);
    }

  }  // namespace

  Song ReadSong(Bytes file, std::string_view name) {
    // 'MThd' and 'MTrk'.
    constexpr std::uint32_t HEADER = 0x4D546864;
    constexpr std::uint32_t TRACK = 0x4D54726B;
    ByteReader reader(file, name);
    if (reader.Position() == file.size() || ReadBig(reader, 4) != HEADER) {
      throw DataError(std::string(name) + ": not a MIDI file");
    }
    const std::uint32_t headerSize = ReadBig(reader, 4);
    const std::size_t headerStart = reader.Position();
    const std::uint32_t type = ReadBig(reader, 2);
    const std::uint32_t trackCount = ReadBig(reader, 2);
    const std::uint32_t ticksPerQuarter = ReadBig(reader, 2);
    // With the highest bit set it counts in frames of a film.
    if (type > 1 || ticksPerQuarter == 0 || ticksPerQuarter >= 0x8000) {
      throw DataError(std::string(name) +
                      ": a kind of MIDI file the game doesn't have");
    }
    reader.Seek(headerStart + headerSize);

    Tracks tracks;
    for (std::uint32_t track = 0; track < trackCount; ++track) {
      const std::uint32_t tag = ReadBig(reader, 4);
      const Bytes content = reader.ReadBytes(ReadBig(reader, 4));
      if (tag == TRACK) {
        ReadTrack(content, name, tracks);
      }
    }
    // Within one tick the tracks come one after another.
    std::ranges::stable_sort(tracks.entries, {}, &Entry::tick);

    Song song;
    double tickLength = 0.5 / ticksPerQuarter;
    double time = 0.0;
    std::uint64_t last = 0;
    const auto goTo = [&](std::uint64_t tick) {
      time += static_cast<double>(tick - last) * tickLength;
      last = tick;
    };
    for (Entry& entry : tracks.entries) {
      goTo(entry.tick);
      if (entry.tempo != 0) {
        tickLength = entry.tempo * 1.0e-6 / ticksPerQuarter;
      } else {
        entry.event.time = time;
        song.events.push_back(entry.event);
      }
    }
    goTo(tracks.end);
    song.length = time;
    return song;
  }

}  // namespace ace::assets
