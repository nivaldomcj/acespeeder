#pragma once

#include "render/gpu/Scene.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ace::viewer {

  constexpr std::string_view USAGE =
      "usage: ace_viewer [options] [model or course]\n"
      "  A model is a file name (machine1.x), a course its stage and number\n"
      "  (1-1). Without one, the viewer starts with the first model.\n"
      "\n"
      "  --data <folder>     the game's data (default: next to the program)\n"
      "  --size <w>x<h>      the window's size (1280x800) or the picture's\n"
      "                      (640x480)\n"
      "  --picture <file>    write a picture (.png) instead of opening a\n"
      "                      window\n"
      "  --camera <9 numbers>  a course's camera, separated by commas: where\n"
      "                      it is, where its front points, where its top\n"
      "                      points\n"
      "  --machine <10 numbers>  a machine on a course: which one (1 to 8),\n"
      "                      then where it is, where its front and its top\n"
      "                      point\n"
      "  --along <place>     where on a course to start: segment and part of\n"
      "                      it, as in 2.5\n"
      "  --time <ticks>      how long what moves has been moving\n"
      "\n"
      "In the window: left and right change the model or course, M and C\n"
      "switch between models and courses, Tab hides the panel, Escape leaves.\n"
      "Drag to turn. The wheel brings a model nearer. In a course, W, A, S, "
      "D,\n"
      "Q and E fly, Shift flies faster and F follows the road.\n";

  struct Options {
    // Empty for the folder next to the program.
    std::filesystem::path data;
    // A model's file name or a course, as the player wrote it.
    std::string subject;
    std::uint32_t width = 1280;
    std::uint32_t height = 800;
    // Empty to open a window.
    std::filesystem::path picture;
    std::optional<render::Placement> camera;
    // From 1 to 8, or 0 for none.
    int machine = 0;
    render::Placement machinePlacement;
    float along = 0.0f;
    float time = 0.0f;
    // Only say how the program is used.
    bool help = false;
  };

  // Throws std::invalid_argument, with the reason, when they make no sense.
  Options ReadOptions(std::span<const std::string_view> arguments);

}  // namespace ace::viewer
