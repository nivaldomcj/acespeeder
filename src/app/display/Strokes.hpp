#pragma once

namespace ace::app {

  // A place in a picture of our own, in whatever units it is drawn in.
  struct Point {
    float x = 0.0f;
    float y = 0.0f;

    bool operator==(const Point&) const = default;
  };

  // A straight line of such a picture. It can be a single point.
  struct Stroke {
    Point from;
    Point to;
  };

  // How far a point is from the nearest one of the line.
  float DistanceTo(const Stroke& stroke, const Point& point);

  // How much of a pixel lies inside a smooth edge, when its middle is so many
  // pixels outside of it.
  float CoverAt(float outside);

}  // namespace ace::app
