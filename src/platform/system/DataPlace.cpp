#include "platform/system/DataPlace.hpp"

#include "assets/files/Files.hpp"

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

namespace ace::platform {

  namespace {

#ifdef SDL_PLATFORM_ANDROID

    // What the app was made with. SDL finds it under names without a / at
    // the front.
    class AppFiles : public assets::Package {
    public:
      [[nodiscard]] bool Has(const std::string& name) const override {
        return SDL_GetPathInfo(name.c_str(), nullptr);
      }

      [[nodiscard]] std::optional<std::string> Read(
          const std::string& name) const override {
        std::size_t size = 0;
        const std::unique_ptr<void, decltype(&SDL_free)> content(
            SDL_LoadFile(name.c_str(), &size), &SDL_free);
        if (!content) {
          return std::nullopt;
        }
        return std::string(static_cast<const char*>(content.get()), size);
      }

      [[nodiscard]] std::optional<std::vector<std::string>> NamesIn(
          const std::string& folder) const override {
        std::vector<std::string> names;
        const bool isRead = SDL_EnumerateDirectory(
            folder.c_str(),
            [](void* to, const char* /*folder*/, const char* name) {
              static_cast<std::vector<std::string>*>(to)->emplace_back(name);
              return SDL_ENUM_CONTINUE;
            },
            &names);
        return isRead ? std::optional(std::move(names)) : std::nullopt;
      }
    };

#endif

  }  // namespace

  std::optional<std::filesystem::path> DataPlace() {
#ifdef SDL_PLATFORM_ANDROID
    std::filesystem::path place = "data";
    assets::Mount(place, std::make_shared<AppFiles>());
    return place;
#else
    const char* const base = SDL_GetBasePath();
    if (base == nullptr) {
      return std::nullopt;
    }
    // SDL's paths are UTF-8 everywhere; a plain string would be read in the
    // system's own encoding on Windows.
    const std::string folder = std::string(base) + "data";
    return std::filesystem::path(std::u8string(folder.begin(), folder.end()));
#endif
  }

}  // namespace ace::platform
