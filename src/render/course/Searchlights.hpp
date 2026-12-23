#pragma once

#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "render/gpu/Scene.hpp"

#include <span>
#include <vector>

namespace ace::render {

  // The searchlights as they are drawn. A race picks their places without
  // looking for other road there, and in the original some shine right
  // through it. Such a one sways another way here, or stands at the nearest
  // place beside its road from where it reaches no road.
  std::vector<game::Searchlight> KeepOffTheRoad(
      const game::Course& course,
      std::span<const game::Searchlight> searchlights);

  // A beam of light that stands on its point, 1 high and at its top 1 wide
  // to each side: flat, brightest along its middle and gone at its sides,
  // where the original's cone has eight hard ones.
  std::vector<Vertex> BuildBeam();

  // A beam's place, turned about its own length so that its face is towards
  // the viewer.
  Placement TurnedTo(const math::Vector3& viewer, Placement beam);

}  // namespace ace::render
