#pragma once

#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "render/course/CourseMesh.hpp"
#include "render/gpu/Scene.hpp"

#include <vector>

namespace ace::render {

  // Where the things beside and over the road stand. ticks is how long the
  // screen has been running, for what moves.

  // Original: 0x40e510 and 0x40e770.
  Placement PlaceGate(const game::Course& course, const game::Gate& gate,
                      float ticks);

  // Original: 0x40e0f0.
  Placement PlaceBuilding(const game::Course& course,
                          const game::Building& building);

  // The sign with the game's name over the start, and the bar that holds
  // it. Original: 0x4189db and 0x418c1c.
  Placement PlaceStartSign(const game::Course& course);
  Placement PlaceStartBar(const game::Course& course);

  // Every race picks new ones at random, as many as the course has segments
  // but one.
  using game::Searchlight;

  // The beam stands on its point, so long and at its far end so wide to each
  // side, and leans so far to both sides, in radians.
  constexpr float BEAM_LENGTH = 6000.0f;
  constexpr float BEAM_RADIUS = 200.0f;
  constexpr float SEARCHLIGHT_SWAY = 0.4f;

  // Upright, in the middle of its swaying, which is about its own x axis.
  Placement StillSearchlight(const game::Course& course,
                             const Searchlight& light);

  // Original: 0x41f310 and 0x41f580.
  Placement PlaceSearchlight(const game::Course& course,
                             const Searchlight& light, float ticks);

  // The haze of a race, on the course, all that stands on it and the ground.
  // It has the color of the sky where that meets the ground.
  Fog RaceHaze(const Color& horizon);

  // The patches of light on the road, one for each of its zones; all kinds
  // look the same. farthest: as BuildRoad's; the original's have two triangles
  // each. Original: 0x41a420.
  std::vector<std::vector<Vertex>> BuildPads(const game::Course& course,
                                             float farthest = ANY_DISTANCE);

  // How the pads look now: their texture has 16 pictures that take turns.
  Look PadLook(float ticks);

}  // namespace ace::render
