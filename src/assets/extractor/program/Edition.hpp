#pragma once

#include <cstdint>

namespace ace::assets::extractor {

  // The two games whose installers we read. The remix is AceSpeeder! again
  // with other courses, and its program does the same in other places
  // (docs/original.md).
  enum class Edition : std::uint8_t { ORIGINAL, REMIX };

}  // namespace ace::assets::extractor
