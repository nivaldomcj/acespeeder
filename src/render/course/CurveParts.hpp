#pragma once

#include "math/space/Vector3.hpp"

#include <algorithm>
#include <cmath>

namespace ace::render {

  // Into how many equal parts a strip of a curved surface has to be divided
  // along its length, so that two flat triangles for each are nowhere farther
  // than this from the surface, or nearly. at(along, across), each from 0 to 1,
  // gives a place on it. The triangles meet on the line from a part's near
  // right corner to its far left one.
  template <typename Surface>
  int PartsWithin(float farthest, const Surface& at) {
    if (std::isinf(farthest)) {
      return 1;
    }
    constexpr int MOST = 64;
    const auto isWithin = [&](float begin, float end) {
      const math::Vector3 nearLeft = at(begin, 0.0f);
      const math::Vector3 nearRight = at(begin, 1.0f);
      const math::Vector3 farLeft = at(end, 0.0f);
      const math::Vector3 farRight = at(end, 1.0f);
      const math::Vector3 front =
          Cross(farRight - nearLeft, nearRight - farLeft);
      const float size = Length(front);
      // Only how far it is over or under them counts: on the way along, a
      // curve needn't be halfway at half its length.
      const auto isClose = [&](float across, const math::Vector3& a,
                               const math::Vector3& b) {
        const math::Vector3 apart =
            at(0.5f * (begin + end), across) - 0.5f * (a + b);
        return std::abs(Dot(apart, front)) <= farthest * size;
      };
      return isClose(0.0f, nearLeft, farLeft) &&
             isClose(0.5f, nearRight, farLeft) &&
             isClose(1.0f, nearRight, farRight);
    };
    int parts = 1;
    for (; parts < MOST; parts *= 2) {
      bool isEnough = true;
      for (int part = 0; part < parts && isEnough; ++part) {
        const auto count = static_cast<float>(parts);
        isEnough = isWithin(static_cast<float>(part) / count,
                            static_cast<float>(part + 1) / count);
      }
      if (isEnough) {
        break;
      }
    }
    return parts;
  }

}  // namespace ace::render
