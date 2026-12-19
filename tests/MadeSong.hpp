#pragma once

#include <cstdint>
#include <initializer_list>
#include <vector>

namespace ace::tests {

  // A MIDI file with these tracks, 100 ticks to a quarter note.
  inline std::vector<std::uint8_t> MadeSong(
      const std::vector<std::vector<std::uint8_t>>& tracks,
      std::uint8_t type = 1) {
    std::vector<std::uint8_t> file{
        'M', 'T', 'h', 'd',  0, 0,
        0,   6,   0,   type, 0, static_cast<std::uint8_t>(tracks.size()),
        0,   100,
    };
    for (const auto& track : tracks) {
      file.insert(file.end(), {
                                  'M',
                                  'T',
                                  'r',
                                  'k',
                                  0,
                                  0,
                                  static_cast<std::uint8_t>(track.size() >> 8U),
                                  static_cast<std::uint8_t>(track.size()),
                              });
      file.insert(file.end(), track.begin(), track.end());
    }
    return file;
  }

}  // namespace ace::tests
