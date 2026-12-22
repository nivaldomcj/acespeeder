#pragma once

#include "assets/extractor/program/ProgramMemory.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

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

    // The light look as a Windows icon file (.ico), in all the sizes that
    // Windows shows. Windows can't change between two looks.
    std::vector<std::uint8_t> windows;

    // The same as a picture (.png) of 256 by 256 pixels, for Linux.
    std::vector<std::uint8_t> picture;

    // The light marks in Android's own format for shapes, and the same in
    // one color, which phones that color all icons alike fill in.
    std::string androidMarks;
    std::string androidShape;

    // Writes both, and what makes an icon of them, into a folder of an
    // Android app's resources. The phone cuts the plate into its own form.
    void WriteToAndroid(const std::filesystem::path& resources) const;
  };

  // Reads the largest icon in AceSpeeder_window.exe.
  AppIcon ReadIcon(const ProgramMemory& program);

}  // namespace ace::assets::extractor
