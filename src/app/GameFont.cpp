#include "app/GameFont.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "platform/SystemFont.hpp"

#include <optional>
#include <system_error>

namespace ace::app {

  render::Font LoadGameFont(const std::filesystem::path& data) {
    std::filesystem::path file = data / "fonts" / "AriBlk.TTF";
    std::error_code ignored;
    if (!std::filesystem::exists(file, ignored)) {
      const std::optional<std::filesystem::path> system =
          platform::SystemFont(platform::FontName::ARIAL_BLACK);
      if (!system) {
        throw assets::DataError(
            "the font Arial Black is missing: build the game again and accept "
            "its license");
      }
      file = *system;
    }
    return {assets::ReadFile(file), file.filename().string()};
  }

}  // namespace ace::app
