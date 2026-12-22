// ace_viewer: shows the game's models and courses, to check them by eye
// and against pictures of the original.
#include "assets/files/DataFolder.hpp"
#include "platform/system/DataPlace.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "viewer/views/CourseView.hpp"
#include "viewer/views/ModelView.hpp"
#include "viewer/views/Options.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

using ace::assets::Picture;
using ace::render::Gpu;
using ace::render::GpuWindow;
using ace::render::PictureRenderer;
using ace::render::Renderer;
using ace::render::RenderError;
using ace::viewer::CourseView;
using ace::viewer::ModelView;
using ace::viewer::Options;
using ace::viewer::View;

namespace {

  // SDL's video, for as long as the program runs.
  class Video {
  public:
    Video() {
      if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw RenderError("SDL_Init");
      }
    }
    ~Video() {
      SDL_Quit();
    }
    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;
    Video(Video&&) = delete;
    Video& operator=(Video&&) = delete;
  };

  std::unique_ptr<View> MakeView(const Gpu& gpu, const Options& options) {
    if (CourseView::IsCourse(options.subject)) {
      return std::make_unique<CourseView>(gpu, options, options.subject);
    }
    return std::make_unique<ModelView>(gpu, options, options.subject);
  }

  void WritePicture(Picture picture, const std::filesystem::path& file) {
    const auto width = static_cast<int>(picture.width);
    const auto height = static_cast<int>(picture.height);
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurfaceFrom(
            width, height, SDL_PIXELFORMAT_RGBA32, picture.pixels.data(),
            width * static_cast<int>(Picture::BYTES_PER_PIXEL)),
        SDL_DestroySurface);
    if (!surface || !SDL_SavePNG(surface.get(), file.string().c_str())) {
      throw RenderError("writing " + file.string());
    }
  }

  // Returns false when the player wants to leave.
  bool HandleEvents(const Gpu& gpu, const std::filesystem::path& data,
                    std::unique_ptr<View>& view, SDL_Window* window) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        return false;
      }
      view->HandleEvent(event);
      if (event.type != SDL_EVENT_KEY_DOWN) {
        continue;
      }
      switch (event.key.key) {
        case SDLK_ESCAPE:
          return false;
        case SDLK_LEFT:
          view->Step(-1);
          break;
        case SDLK_RIGHT:
          view->Step(1);
          break;
        case SDLK_M:
          view = MakeView(gpu, {.data = data});
          break;
        case SDLK_C:
          view = MakeView(gpu, {.data = data, .subject = "1-1"});
          break;
        default:
          continue;
      }
      SDL_SetWindowTitle(window, view->Title().c_str());
    }
    return true;
  }

  void RunWindow(const Gpu& gpu, const Options& options,
                 std::unique_ptr<View> view) {
    GpuWindow window(gpu, view->Title().c_str(),
                     static_cast<int>(options.width),
                     static_cast<int>(options.height));
    Renderer renderer(gpu, window.ColorFormat());
    std::uint64_t last = SDL_GetTicksNS();
    while (HandleEvents(gpu, options.data, view, window.Handle())) {
      const std::uint64_t now = SDL_GetTicksNS();
      view->Advance(static_cast<float>(now - last) / 1.0e9f);
      last = now;
      renderer.DrawTo(window, view->MakeScene());
    }
  }

  void Run(Options options) {
    const Video video;
    if (options.data.empty()) {
      const auto place = ace::platform::DataPlace();
      if (!place) {
        throw RenderError("SDL_GetBasePath");
      }
      options.data = *place;
    }
    const ace::assets::DataFolder data(options.data);
    const Gpu gpu;
    std::unique_ptr<View> view = MakeView(gpu, options);
    if (options.picture.empty()) {
      RunWindow(gpu, options, std::move(view));
      return;
    }
    WritePicture(PictureRenderer(gpu).Draw(view->MakeScene(), options.width,
                                           options.height),
                 options.picture);
  }

}  // namespace

int main(int argc, char* argv[]) {
  try {
    const std::span<char*> all(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> arguments(all.begin() + 1, all.end());
    const Options options = ace::viewer::ReadOptions(arguments);
    if (options.help) {
      std::cout << ace::viewer::USAGE;
      return 0;
    }
    Run(options);
    return 0;
  } catch (const std::invalid_argument& error) {
    std::cerr << "ace_viewer: " << error.what() << "\n\n" << ace::viewer::USAGE;
    return 2;
  } catch (const std::exception& error) {
    std::cerr << "ace_viewer: " << error.what() << '\n';
    return 1;
  }
}
