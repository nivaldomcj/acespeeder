#pragma once

#include "assets/formats/Picture.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace ace::viewer {

  // The text of SDL and of the panel is UTF-8 everywhere; a plain string would
  // be read in the system's own encoding on Windows.
  std::filesystem::path PathOf(std::string_view text);
  std::string TextOf(const std::filesystem::path& path);

  // Writes a .png file. Throws RenderError when it can't.
  void WritePicture(assets::Picture picture, const std::filesystem::path& file);

  // A place for a new picture in this folder: <name>.png, or with the next
  // free number, as in <name>_2.png. No file is ever written over.
  std::filesystem::path FreePlace(const std::filesystem::path& folder,
                                  std::string_view name);

}  // namespace ace::viewer
