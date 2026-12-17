#include "assets/extractor/FontPackage.hpp"

#include "assets/DataError.hpp"
#include "assets/DataFolder.hpp"
#include "assets/Files.hpp"
#include "assets/extractor/Cabinet.hpp"
#include "assets/extractor/Sha256.hpp"

#include <cstddef>
#include <utility>

namespace ace::assets::extractor {

  namespace {

    constexpr std::string_view FONT = "AriBlk.TTF";

    // Where the license text is in the package. Only one version of the
    // package is accepted, so there is nothing to search for.
    constexpr std::size_t LICENSE_OFFSET = 153860;
    constexpr std::size_t LICENSE_SIZE = 4919;

  }  // namespace

  FontPackage::FontPackage(std::vector<std::uint8_t> content)
      : content(std::move(content)) {
    if (Sha256(this->content) != SHA256) {
      throw DataError("this is not Microsoft's arialb32.exe font package");
    }
  }

  std::string FontPackage::License() const {
    std::string text;
    for (const std::uint8_t c :
         Bytes(content).subspan(LICENSE_OFFSET, LICENSE_SIZE)) {
      if (c >= 0x80) {  // Latin-1 to UTF-8
        const std::uint32_t code = c;
        text += static_cast<char>(0xC0U | code >> 6U);
        text += static_cast<char>(0x80U | (code & 0x3FU));
      } else if (c != '\r') {
        text += static_cast<char>(c);
      }
    }
    return text;
  }

  std::vector<std::uint8_t> FontPackage::ReadFont() const {
    return Cabinet::FindIn(content).ReadFile(FONT);
  }

  void FontPackage::WriteFont(const std::filesystem::path& folder) const {
    const DataFolder data(folder);
    const std::filesystem::path font = data.Path() / "fonts" / FONT;
    std::filesystem::create_directories(font.parent_path());
    // It gets its name only once it is whole: build.sh takes a font that is
    // there as done.
    std::filesystem::path unfinished = font;
    unfinished += ".new";
    WriteFile(unfinished, ReadFont());
    std::filesystem::rename(unfinished, font);
  }

}  // namespace ace::assets::extractor
