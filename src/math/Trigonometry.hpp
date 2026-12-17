#pragma once

namespace ace::math {

  // Sine and cosine of an angle in radians, to within one unit in the last
  // place for angles up to a million. They give the same bits on every
  // platform, which the standard library's do not: they use only
  // operations that are exact or correctly rounded everywhere.
  double Sin(double angle);
  double Cos(double angle);

}  // namespace ace::math
