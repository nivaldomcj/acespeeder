#pragma once

#include "app/display/PictureFrame.hpp"
#include "app/overlay/Overlay.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/text/Font.hpp"
#include "render/text/Text.hpp"

#include <filesystem>
#include <vector>

namespace ace::app {

  // Draws overlays, with the game's flat pictures and its font. The Gpu must
  // outlive it.
  class OverlayPainter {
  public:
    // textures is the data folder's. Throws DataError when a picture is
    // missing.
    OverlayPainter(const render::Gpu& gpu,
                   const std::filesystem::path& textures, render::Font font);

    // frame: how the picture lies in the window. As with
    // render::TextWriter::SetScale, what was added at another scale must not
    // be drawn any more.
    void Add(std::vector<render::FlatItem>& flats, const Overlay& overlay,
             const PictureFrame& frame);

    // Draws the letters of an overlay that comes later in this frame, so that
    // its first picture doesn't have to wait for them.
    void Ready(const Overlay& later, const PictureFrame& frame);

  private:
    // By Sheet.
    std::vector<render::Texture> sheets;
    render::TextWriter writer;
  };

}  // namespace ace::app
