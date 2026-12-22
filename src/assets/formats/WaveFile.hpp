#pragma once

#include "assets/files/ByteReader.hpp"

#include <string_view>
#include <vector>

namespace ace::assets {

  // A recorded sound: one channel of samples from -1 to 1.
  struct Recording {
    // Samples a second.
    int rate = 0;
    std::vector<float> samples;
  };

  // Reads a WAV file of 8 or 16 bits with one channel, as all of the game's
  // are. name is the file's, for error messages. Throws DataError.
  Recording ReadWave(Bytes file, std::string_view name);

}  // namespace ace::assets
