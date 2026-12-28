#pragma once

#include "render/gpu/Scene.hpp"
#include "viewer/views/Controls.hpp"
#include "viewer/views/ShownLook.hpp"
#include "viewer/views/UsedTextures.hpp"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace ace::viewer {

  // One of the kinds of thing the viewer can show.
  class View {
  public:
    View() = default;
    virtual ~View() = default;
    View(const View&) = delete;
    View& operator=(const View&) = delete;
    View(View&&) = delete;
    View& operator=(View&&) = delete;

    // The name of what it shows now, as in the list of all (Subjects).
    [[nodiscard]] virtual std::string Subject() const = 0;
    // The same for the window's title.
    [[nodiscard]] virtual std::string Title() const = 0;

    // Shows the next thing (1) or the one before (-1), around in a circle.
    // Throws DataError when it can't be read, and still shows the old one then.
    // So does setting one of the controls.
    virtual void Step(int by) = 0;

    virtual void HandleEvent(const SDL_Event& event) = 0;

    // Lets this much real time pass. hasKeys: whether the keys that are held
    // down are meant for the view.
    virtual void Advance(float seconds, bool hasKeys) = 0;

    [[nodiscard]] virtual render::Scene MakeScene() = 0;

    // What can be changed of it, as it is now.
    [[nodiscard]] virtual std::vector<ControlGroup> MakeControls() = 0;

    // Also the part of the look that this view has no use for, for the next.
    [[nodiscard]] virtual const ShownLook& Look() const = 0;

    // Of what it shows, without its machine. It can take a moment
    // (Models::Used).
    [[nodiscard]] virtual std::vector<UsedTexture> ReadTextures() = 0;
  };

}  // namespace ace::viewer
