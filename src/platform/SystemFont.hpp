#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

namespace ace::platform {

  // The fonts the game uses, which come with macOS and Windows.
  enum class FontName : std::uint8_t { ARIAL, ARIAL_BLACK };

  // The system's own copy of a font. None where it has none.
  std::optional<std::filesystem::path> SystemFont(FontName name);

}  // namespace ace::platform
