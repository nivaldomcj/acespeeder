#pragma once

#include "app/display/PictureFrame.hpp"
#include "app/overlay/CourseMap.hpp"
#include "app/overlay/RaceMap.hpp"
#include "game/course/Course.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"

#include <optional>
#include <vector>

namespace ace::app {

  // The pictures of one course's map: its road and the dots of the machines,
  // each drawn once at the real screen's pixels. The Gpu must outlive it.
  class DrawnMap {
  public:
    DrawnMap(const render::Gpu& gpu, const game::Course& course);

    [[nodiscard]] const CourseMap& Map() const;

    // So many of the real screen's pixels make one unit from now on. As with
    // render::TextWriter::SetScale, what was added at another scale must not
    // be drawn any more. Another scale takes a moment.
    void SetScale(const render::PixelScale& next);

    // At the last scale set, which is the frame's.
    void Add(std::vector<render::FlatItem>& flats, const RaceMap& shown,
             const PictureFrame& frame) const;

  private:
    struct Pictures {
      render::Texture road;
      render::Texture player;
      render::Texture other;
    };

    const render::Gpu* gpu;
    CourseMap map;
    render::PixelScale scale;
    // None before the first scale.
    std::optional<Pictures> pictures;
  };

}  // namespace ace::app
