#pragma once

#include "math/space/Vector3.hpp"

namespace ace::math {

  // Which way something points: where its own right, up and forward are in
  // the world. Each is one unit long and at right angles to the others.
  struct Orientation {
    Vector3 right{.x = 1.0f};
    Vector3 up{.y = 1.0f};
    Vector3 forward{.z = 1.0f};

    bool operator==(const Orientation&) const = default;
  };

  // A vector given in something's own directions, in the world's.
  // Original: 0x41dd20.
  Vector3 ToWorld(const Vector3& vector, const Orientation& orientation);

  // The way back: a vector of the world's, in something's own directions.
  // Original: 0x41dd90.
  Vector3 ToLocal(const Vector3& vector, const Orientation& orientation);

  // The first orientation, given in the second one's own directions, in the
  // world's: turn * facing turns something that faces facing about its own
  // axes. Original: 0x41d680.
  Orientation operator*(const Orientation& inner, const Orientation& outer);

  // Turns by an angle in radians about the x, y or z axis.
  // Original: 0x41db30.
  Orientation AroundX(float angle);
  Orientation AroundY(float angle);
  Orientation AroundZ(float angle);

  // Faces from one point to another and stands upright. The points must not
  // be one above the other. Original: 0x41dbd0.
  Orientation Facing(const Vector3& from, const Vector3& to);

  // The same, but leaning so that up is its way up.
  Orientation Facing(const Vector3& from, const Vector3& to, const Vector3& up);

}  // namespace ace::math
