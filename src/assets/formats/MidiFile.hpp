#pragma once

#include "assets/files/ByteReader.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace ace::assets {

  // What a synthesizer is told at one moment of a song.
  struct MidiEvent {
    // In seconds from the song's beginning.
    double time = 0.0;
    // What to do (its upper four bits) and on which channel.
    std::uint8_t status = 0;
    std::uint8_t first = 0;
    std::uint8_t second = 0;

    [[nodiscard]] int Kind() const {
      return status >> 4U;
    }
    [[nodiscard]] int Channel() const {
      return static_cast<int>(status & 0xFU);
    }

    bool operator==(const MidiEvent&) const = default;
  };

  struct Song {
    std::vector<MidiEvent> events;
    // In seconds. Nothing comes after it.
    double length = 0.0;
  };

  // Reads a Standard MIDI file of type 0 or 1. System Exclusive messages are
  // left out: the game's songs only say with them which kind of synthesizer
  // to be, which is settled here (docs/decisions.md). name is the file's, for
  // error messages. Throws DataError.
  Song ReadSong(Bytes file, std::string_view name);

}  // namespace ace::assets
