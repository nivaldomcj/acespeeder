#pragma once

#include "math/space/Orientation.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>

namespace ace::tests {

  // The largest of some differences. One that is not a number counts as
  // endless: std::max alone can drop it, and a comparison with the original
  // would pass without having compared anything.
  inline float Worst(std::initializer_list<float> differences) {
    const bool broken = std::ranges::any_of(
        differences, [](float difference) { return std::isnan(difference); });
    return broken ? std::numeric_limits<float>::infinity()
                  : std::ranges::max(differences);
  }

  // How far the ends of the axes are apart.
  inline float Apart(const math::Orientation& a, const math::Orientation& b) {
    return Worst({
        Length(a.right - b.right),
        Length(a.up - b.up),
        Length(a.forward - b.forward),
    });
  }

}  // namespace ace::tests
