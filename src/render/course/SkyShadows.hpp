#pragma once

#include "game/course/Course.hpp"
#include "render/course/CourseMesh.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelCache.hpp"

#include <span>
#include <vector>

namespace ace::render {

  // The shadows that things throw in the light of a course's sky, which the
  // original doesn't have, still without what throws them. light: the
  // course's (SkyLights). It is as low as it is in the sky's picture, and a
  // machine's shadow would lie far away from it: for the shadows it stands
  // higher, on the same side.
  // hasCourse: whether all of the course throws them, which are seen from
  // farther away than the machines'.
  ThrownShadows ShadowsUnder(const Light& light, bool hasCourse);

  // All of a course that stands still and throws shadows, as one mesh: its
  // road with the walls, and its buildings.
  std::vector<Vertex> CastersOf(const game::Course& course,
                                std::span<const RoadPiece> road,
                                bool hasBuildings, const ModelCache& models);

}  // namespace ace::render
