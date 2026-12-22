#pragma once

#include "assets/files/ByteReader.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ace::assets::extractor {

  // One data block of a cabinet: its packed bytes and how many bytes they
  // unpack to.
  struct PackedBlock {
    Bytes data;
    std::size_t unpackedSize = 0;
  };

  // Unpacks a cabinet folder packed with LZX. windowBits is the size of the
  // window as a power of two, 15 to 21. Throws DataError when the data is
  // damaged.
  //
  // Written from Microsoft's description of LZX ([MS-PATCH], which covers
  // the later variant LZX DELTA). In a cabinet the stream has no chunk
  // sizes, matches of at most 257 bytes and no reference data; each data
  // block starts on a 16-bit boundary and unpacks to 32 KiB, the last one
  // to what is left.
  std::vector<std::uint8_t> UnpackLzx(int windowBits,
                                      std::span<const PackedBlock> blocks);

}  // namespace ace::assets::extractor
