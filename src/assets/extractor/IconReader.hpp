#pragma once

#include "assets/extractor/ProgramMemory.hpp"

#include <filesystem>
#include <string>

namespace ace::assets::extractor {

  // The app's icon: the original's own, in a light and a dark look. Its few
  // pixels are drawn as shapes, which stay sharp at any size.
  struct AppIcon {
    // SVG pictures of the marks alone, without anything behind them.
    std::string light;
    std::string dark;

    // Writes it as a document of Apple's Icon Composer (a folder named
    // .icon), from which Xcode's tools make the icons of a Mac, an iPhone
    // and an iPad.
    void WriteTo(const std::filesystem::path& document) const;
  };

  // Reads the largest icon in AceSpeeder_window.exe.
  AppIcon ReadIcon(const ProgramMemory& program);

}  // namespace ace::assets::extractor
