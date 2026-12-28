#include "viewer/panel/Interface.hpp"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

namespace ace::viewer {

  namespace {

    // Everything as large as the window's screen wants it. A Mac counts in
    // points, which are large enough. Other systems count in pixels and say how
    // much larger all should be.
    void FitToScreen(SDL_Window* window) {
      ImGuiStyle style;
      ImGui::StyleColorsDark(&style);
      const float density = SDL_GetWindowPixelDensity(window);
      const float larger =
          density > 0.0f ? SDL_GetWindowDisplayScale(window) / density : 1.0f;
      if (larger > 1.0f) {
        style.ScaleAllSizes(larger);
        style.FontScaleDpi = larger;
      }
      ImGui::GetStyle() = style;
    }

  }  // namespace

  Interface::Interface(const render::Gpu& gpu,
                       const render::GpuWindow& window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    // It would leave a file in the folder the viewer is started from.
    ImGui::GetIO().IniFilename = nullptr;
    FitToScreen(window.Handle());
    ImGui_ImplSDLGPU3_InitInfo info;
    info.Device = gpu.Device();
    info.ColorTargetFormat = window.ColorFormat();
    if (!ImGui_ImplSDL3_InitForSDLGPU(window.Handle()) ||
        !ImGui_ImplSDLGPU3_Init(&info)) {
      throw render::RenderError("starting the panel");
    }
  }

  Interface::~Interface() {
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  }

  bool Interface::Take(const SDL_Event& event) {
    ImGui_ImplSDL3_ProcessEvent(&event);
    const ImGuiIO& io = ImGui::GetIO();
    switch (event.type) {
      case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        FitToScreen(SDL_GetWindowFromID(event.window.windowID));
        return false;
      case SDL_EVENT_MOUSE_MOTION:
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
      case SDL_EVENT_MOUSE_BUTTON_UP:
      case SDL_EVENT_MOUSE_WHEEL:
        return io.WantCaptureMouse;
      case SDL_EVENT_KEY_DOWN:
      case SDL_EVENT_KEY_UP:
        return TakesKeys();
      default:
        return false;
    }
  }

  bool Interface::TakesKeys() {
    // An open list of choices counts too, which ImGui doesn't see that way.
    return ImGui::GetIO().WantCaptureKeyboard ||
           ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
  }

  void Interface::Begin() {
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
  }

  void Interface::End() {
    ImGui::Render();
  }

  void Interface::DrawOver(const render::WindowPicture& picture) {
    ImDrawData* const drawn = ImGui::GetDrawData();
    // After a resize the picture still has the window's old size, and nothing
    // may be drawn beyond it: the panel is stretched with it, for this one.
    if (drawn->DisplaySize.x > 0.0f && drawn->DisplaySize.y > 0.0f) {
      drawn->FramebufferScale = {
          static_cast<float>(picture.width) / drawn->DisplaySize.x,
          static_cast<float>(picture.height) / drawn->DisplaySize.y,
      };
    }
    ImGui_ImplSDLGPU3_PrepareDrawData(drawn, picture.commands.get());
    const SDL_GPUColorTargetInfo target{
        .texture = picture.target,
        .load_op = SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass* const pass =
        SDL_BeginGPURenderPass(picture.commands.get(), &target, 1, nullptr);
    if (pass == nullptr) {
      throw render::RenderError("SDL_BeginGPURenderPass");
    }
    ImGui_ImplSDLGPU3_RenderDrawData(drawn, picture.commands.get(), pass);
    SDL_EndGPURenderPass(pass);
  }

}  // namespace ace::viewer
