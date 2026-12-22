#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/base/Random.hpp"
#include "game/course/Course.hpp"
#include "math/space/Vector3.hpp"

#include <vector>

namespace ace::game {

  // A stretch of road that shines in another colour, the most in its
  // middle.
  struct TintedStretch {
    // Segment + how far along it.
    float begin = 0.0f;
    float end = 0.0f;
    // Red, green and blue, added to the road's colour at a fifth of this
    // at most: one of them 1 or -1, the others half as much the other way.
    math::Vector3 change;

    bool operator==(const TintedStretch&) const = default;
  };

  // A searchlight beside the road, which sways.
  struct Searchlight {
    // Segment + how far along it.
    float position = 0.0f;
    // World units from the road's middle: 1,500 to 5,000 to either side.
    float sideways = 0.0f;
    // Which way it sways, in radians, and where in its swaying it starts.
    float turn = 0.0f;
    float phase = 0.0f;

    bool operator==(const Searchlight&) const = default;
  };

  // What a race or a course demo puts on its course at random, only for the
  // looks: the original picks it anew each time.
  struct CourseDressing {
    std::vector<TintedStretch> tinted;
    std::vector<Searchlight> searchlights;

    void AddTo(Fingerprint& fingerprint) const;

    bool operator==(const CourseDressing&) const = default;
  };

  // Original: 0x40b340 and 0x41f490, in Course_Setup.
  CourseDressing DressCourse(const Course& course, Random& random);

}  // namespace ace::game
