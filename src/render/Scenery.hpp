#pragma once

#include "game/Course.hpp"
#include "render/Scene.hpp"

#include <vector>

namespace ace::render {

  // The original's screens have a clock of their own, which what flickers
  // and changes on them follows. It goes on by this much each tick.
  constexpr float SCREEN_TIME_PER_TICK = 1.65f;

  // The original's ticks are 33 ms long.
  constexpr float TICKS_PER_SECOND = 1.0f / 0.033f;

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

  // A searchlight beside the road, which sways. Every race picks new ones at
  // random, as many as the course has segments but one.
  struct Searchlight {
    // Segment + how far along it.
    float position = 0.0f;
    // World units from the road's middle: 1,500 to 5,000 to either side.
    float sideways = 0.0f;
    // Which way it sways, in radians, and where in its swaying it starts.
    float turn = 0.0f;
    float phase = 0.0f;
  };

  // Original: 0x41f310 and 0x41f580.
  Placement PlaceSearchlight(const game::Course& course,
                             const Searchlight& light, float ticks);

  // The fog of a race, on the course and all that stands on it.
  Fog RaceFog();

  // The patches of light on the road where its zones are, two triangles for
  // each zone; all kinds look the same. Original: 0x41a420.
  std::vector<Vertex> BuildPads(const game::Course& course);

  // How the pads look now: their texture has 16 pictures that take turns.
  Look PadLook(float ticks);

}  // namespace ace::render
