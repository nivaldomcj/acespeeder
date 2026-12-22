#pragma once

#include "assets/files/ByteReader.hpp"

#include <string>

namespace ace::assets::extractor {

  // The SHA-256 of the data (FIPS 180-4), as 64 lowercase hex digits.
  std::string Sha256(Bytes data);

}  // namespace ace::assets::extractor
