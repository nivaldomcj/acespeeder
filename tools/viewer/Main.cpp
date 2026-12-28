// ace_viewer: shows the game's models and courses, to check them by eye
// and against pictures of the original.
#include "assets/files/DataError.hpp"
#include "assets/files/DataFolder.hpp"
#include "platform/system/DataPlace.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "viewer/panel/Interface.hpp"
#include "viewer/panel/Panel.hpp"
#include "viewer/pictures/PictureFile.hpp"
#include "viewer/views/CourseView.hpp"
#include "viewer/views/DrawnCount.hpp"
#include "viewer/views/ModelView.hpp"
#include "viewer/views/Models.hpp"
#include "viewer/views/Options.hpp"
#include "viewer/views/Subjects.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ace::render::Gpu;
using ace::render::GpuWindow;
using ace::render::PictureRenderer;
using ace::render::Renderer;
using ace::render::RenderError;
using ace::viewer::CourseView;
using ace::viewer::Interface;
using ace::viewer::Models;
using ace::viewer::ModelView;
using ace::viewer::Options;
using ace::viewer::Panel;
using ace::viewer::PanelWishes;
using ace::viewer::ShownLook;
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

  std::unique_ptr<View> MakeView(Models& models, const Options& options,
                                 const ShownLook& look = {}) {
    if (CourseView::IsCourse(options.subject)) {
      return std::make_unique<CourseView>(models, options, look,
                                          options.subject);
    }
    return std::make_unique<ModelView>(models, options, look, options.subject);
  }

  // Where the panel saves pictures at first: the folder a system has for
  // them, or else the one the viewer is started from.
  std::filesystem::path PicturesFolder() {
    const char* const folder = SDL_GetUserFolder(SDL_FOLDER_PICTURES);
    return folder != nullptr ? ace::viewer::PathOf(folder)
                             : std::filesystem::current_path();
  }

  // The viewer's window: a view and the panel over it.
  class Viewer {
  public:
    Viewer(Models& models, const Options& options)
        : models(&models),
          view(MakeView(models, options)),
          window(models.Gpu(), view->Title().c_str(),
                 static_cast<int>(options.width),
                 static_cast<int>(options.height)),
          renderer(models.Gpu(), window.ColorFormat()),
          gui(models.Gpu(), window),
          panel(ace::viewer::SubjectsIn(models.Data()), PicturesFolder()) {}

    void Run() {
      std::uint64_t last = SDL_GetTicksNS();
      while (HandleEvents()) {
        // What takes long, such as another course, is no time to move on.
        constexpr float LONGEST = 0.1f;
        const std::uint64_t now = SDL_GetTicksNS();
        view->Advance(
            std::min(static_cast<float>(now - last) / 1.0e9f, LONGEST),
            !Interface::TakesKeys());
        last = now;
        Interface::Begin();
        const PanelWishes wishes = panel.Draw(*view, drawn);
        Interface::End();
        Grant(wishes);
        // Only now, as a wish can change what it is made of.
        const ace::render::Scene scene = view->MakeScene();
        drawn = ace::viewer::CountOf(scene);
        Draw(scene);
        if (wishes.savesPicture) {
          Save(scene);
        }
      }
    }

  private:
    // Returns false when the player wants to leave.
    bool HandleEvents() {
      SDL_Event event;
      while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
          return false;
        }
        if (Interface::Take(event)) {
          continue;
        }
        view->HandleEvent(event);
        if (event.type == SDL_EVENT_KEY_DOWN && !HandleKey(event.key.key)) {
          return false;
        }
      }
      return true;
    }

    bool HandleKey(SDL_Keycode key) {
      switch (key) {
        case SDLK_ESCAPE:
          return false;
        case SDLK_TAB:
          panel.Hide(!panel.IsHidden());
          break;
        case SDLK_LEFT:
          Change([this] { view->Step(-1); });
          break;
        case SDLK_RIGHT:
          Change([this] { view->Step(1); });
          break;
        case SDLK_M:
          Change([this] { Show(""); });
          break;
        case SDLK_C:
          Change([this] { Show("1-1"); });
          break;
        default:
          break;
      }
      return true;
    }

    // Changes what is shown. If one of the game's files can't be read, it
    // stays as it was, and the panel says why.
    void Change(const std::function<void()>& change) {
      try {
        change();
      } catch (const ace::assets::DataError& error) {
        panel.Say(error.what());
      }
      SDL_SetWindowTitle(window.Handle(), view->Title().c_str());
    }

    void Show(const std::string& subject) {
      view = MakeView(*models, {.subject = subject}, view->Look());
    }

    void Grant(const PanelWishes& wishes) {
      for (const std::function<void()>& change : wishes.changes) {
        Change(change);
      }
      if (wishes.subject) {
        Change([&] { Show(*wishes.subject); });
      }
    }

    void Draw(const ace::render::Scene& scene) {
      ace::render::WindowPicture picture = window.TakePicture();
      if (picture.target != nullptr) {
        renderer.Draw(scene, picture.commands.get(), picture.target,
                      picture.width, picture.height);
        Interface::DrawOver(picture);
      } else {
        // Nobody sees the window, and no screen says when to go on.
        constexpr std::uint32_t REST = 20;
        SDL_Delay(REST);
      }
      if (!SDL_SubmitGPUCommandBuffer(picture.commands.release())) {
        throw RenderError("SDL_SubmitGPUCommandBuffer");
      }
      window.WaitForPicture();
    }

    // As large as the window, without the panel.
    void Save(const ace::render::Scene& scene) {
      const auto [width, height] = window.NextPictureSize();
      try {
        ace::assets::Picture picture =
            PictureRenderer(models->Gpu()).Draw(scene, width, height);
        // Drawing takes a moment, in which another viewer could take the name.
        const std::filesystem::path place = ace::viewer::FreePlace(
            panel.Pictures(),
            ace::viewer::TextOf(ace::viewer::PathOf(view->Subject()).stem()));
        ace::viewer::WritePicture(std::move(picture), place);
        panel.Say(std::format("Saved {} ({}x{})", ace::viewer::TextOf(place),
                              width, height));
      } catch (const RenderError& error) {
        panel.Say(error.what());
      }
    }

    Models* models;
    std::unique_ptr<View> view;
    GpuWindow window;
    Renderer renderer;
    Interface gui;
    Panel panel;
    ace::viewer::DrawnCount drawn;
  };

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
    Models models(gpu, options.data);
    if (options.picture.empty()) {
      Viewer(models, options).Run();
      return;
    }
    const std::unique_ptr<View> view = MakeView(models, options);
    ace::viewer::WritePicture(
        PictureRenderer(gpu).Draw(view->MakeScene(), options.width,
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
