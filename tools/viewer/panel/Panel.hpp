#pragma once

#include "viewer/views/DrawnCount.hpp"
#include "viewer/views/Subjects.hpp"
#include "viewer/views/View.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ace::viewer {

  // What was picked in the panel. It does none of it itself: a view that
  // changes makes the scene drawn before useless, and reading the game's files
  // can fail.
  struct PanelWishes {
    // Of the view, in this order.
    std::vector<std::function<void()>> changes;
    // A model or a course to show.
    std::optional<std::string> subject;
    bool savesPicture = false;
  };

  // The column at the window's left side: the list of all models and courses,
  // and what can be seen and changed of the one that is shown.
  class Panel {
  public:
    // pictures: the folder where they are saved, until another is typed in.
    Panel(Subjects subjects, const std::filesystem::path& pictures);

    // Draws it for this picture, between an Interface's Begin and End. drawn:
    // of the view's last picture.
    PanelWishes Draw(View& view, const DrawnCount& drawn);

    void Hide(bool isNowHidden);
    [[nodiscard]] bool IsHidden() const;

    // Where pictures go now.
    [[nodiscard]] std::filesystem::path Pictures() const;
    // Shows a line of text for some seconds, also while the panel is hidden.
    void Say(std::string text);

  private:
    // left: where the panel ends.
    void DrawSaid(float left) const;
    void DrawList(const View& view, PanelWishes& wishes);
    void DrawNames(std::string_view title,
                   const std::vector<std::string>& names,
                   const std::string& shown, PanelWishes& wishes);
    void DrawDetails(View& view, const DrawnCount& drawn);
    void DrawSaving(PanelWishes& wishes);

    Subjects subjects;
    std::string search;
    // The one shown in the last picture: when it is another, the list goes
    // there.
    std::string lastShown;
    std::string pictures;
    std::string said;
    // In milliseconds, as SDL_GetTicks counts them.
    std::uint64_t saidUntil = 0;
    bool isHidden = false;

    // Read once for each subject and set of textures, when they are to be
    // seen.
    std::vector<UsedTexture> textures;
    std::string texturesOf;
    render::TextureSet texturesWith = render::TextureSet::ORIGINAL;
  };

}  // namespace ace::viewer
