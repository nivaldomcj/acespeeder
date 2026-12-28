#include "viewer/panel/Panel.hpp"

#include "viewer/pictures/PictureFile.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>
#include <variant>

namespace ace::viewer {

  namespace {

    // How wide the panel and how high the list is at first, in the height of a
    // line, so that they fit letters of any size.
    constexpr float WIDTH = 24.0f;
    constexpr float NARROWEST = 16.0f;
    constexpr float LIST_HEIGHT = 14.0f;

    void Say(const std::string& text) {
      ImGui::TextUnformatted(text.c_str());
    }

    void SayWrapped(const std::string& text) {
      ImGui::PushTextWrapPos(0.0f);
      Say(text);
      ImGui::PopTextWrapPos();
    }

    // Each adds what was picked to the wishes.
    void Draw(const Switch& each, PanelWishes& wishes) {
      bool isOn = each.isOn;
      if (ImGui::Checkbox(each.name.c_str(), &isOn)) {
        wishes.changes.emplace_back([set = each.set, isOn] { set(isOn); });
      }
    }

    void Draw(const Choice& each, PanelWishes& wishes) {
      if (!ImGui::BeginCombo(each.name.c_str(),
                             each.options.at(each.picked).c_str())) {
        return;
      }
      for (std::size_t i = 0; i < each.options.size(); ++i) {
        const bool isPicked = i == each.picked;
        if (ImGui::Selectable(each.options.at(i).c_str(), isPicked) &&
            !isPicked) {
          wishes.changes.emplace_back([set = each.set, i] { set(i); });
        }
      }
      if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ImGui::CloseCurrentPopup();
      }
      ImGui::EndCombo();
    }

    void Draw(const Slider& each, PanelWishes& wishes) {
      float value = each.value;
      const std::string format = std::format("%.{}f", each.digits);
      if (ImGui::SliderFloat(each.name.c_str(), &value, each.low, each.high,
                             format.c_str())) {
        wishes.changes.emplace_back([set = each.set, value] { set(value); });
      }
    }

    void Draw(const ControlGroup& group, PanelWishes& wishes) {
      if (!ImGui::CollapsingHeader(group.name.c_str(),
                                   ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
      }
      ImGui::PushID(group.name.c_str());
      for (const Control& control : group.controls) {
        std::visit([&](const auto& each) { Draw(each, wishes); }, control);
      }
      ImGui::PopID();
    }

    std::string_view NameOf(UsedTexture::Kind kind) {
      switch (kind) {
        case UsedTexture::Kind::ORIGINAL:
          return "original";
        case UsedTexture::Kind::ENLARGED:
          return "enlarged";
        case UsedTexture::Kind::ADDED:
          return "added";
        case UsedTexture::Kind::MISSING:
          break;
      }
      return "missing";
    }

    void DrawRow(const UsedTexture& texture) {
      constexpr ImVec4 WARNING(1.0f, 0.6f, 0.3f, 1.0f);
      const bool isMissing = texture.kind == UsedTexture::Kind::MISSING;
      ImGui::TableNextRow();
      if (isMissing) {
        ImGui::PushStyleColor(ImGuiCol_Text, WARNING);
      }
      ImGui::TableNextColumn();
      Say(texture.name);
      ImGui::TableNextColumn();
      Say(isMissing ? "" : std::format("{}x{}", texture.width, texture.height));
      ImGui::TableNextColumn();
      Say(std::string(NameOf(texture.kind)));
      if (isMissing) {
        ImGui::PopStyleColor();
      }
    }

  }  // namespace

  Panel::Panel(Subjects subjects, const std::filesystem::path& pictures)
      : subjects(std::move(subjects)), pictures(TextOf(pictures)) {}

  void Panel::Hide(bool isNowHidden) {
    isHidden = isNowHidden;
  }

  bool Panel::IsHidden() const {
    return isHidden;
  }

  std::filesystem::path Panel::Pictures() const {
    return PathOf(pictures);
  }

  void Panel::Say(std::string text) {
    constexpr std::uint64_t LASTS = 8000;
    said = std::move(text);
    saidUntil = SDL_GetTicks() + LASTS;
  }

  PanelWishes Panel::Draw(View& view, const DrawnCount& drawn) {
    PanelWishes wishes;
    const ImVec2 window = ImGui::GetIO().DisplaySize;
    if (window.x <= 0.0f || window.y <= 0.0f) {
      // A minimized window has no size, and the panel would lose its own.
      return wishes;
    }
    if (isHidden) {
      DrawSaid(0.0f);
      return wishes;
    }
    const float line = ImGui::GetFontSize();
    const float narrowest = NARROWEST * line;
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize({WIDTH * line, window.y}, ImGuiCond_FirstUseEver);
    // As high as the window, and as wide as it is pulled.
    ImGui::SetNextWindowSizeConstraints(
        {narrowest, window.y}, {std::max(window.x, narrowest), window.y});
    ImGui::SetNextWindowBgAlpha(0.85f);
    ImGui::Begin("Panel", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
    ImGui::PushItemWidth(-7.0f * line);
    DrawList(view, wishes);
    for (const ControlGroup& group : view.MakeControls()) {
      viewer::Draw(group, wishes);
    }
    DrawSaving(wishes);
    DrawDetails(view, drawn);
    ImGui::PopItemWidth();
    const float right = ImGui::GetWindowWidth();
    ImGui::End();
    DrawSaid(right);
    return wishes;
  }

  void Panel::DrawSaid(float left) const {
    if (said.empty() || SDL_GetTicks() >= saidUntil) {
      return;
    }
    const float away = ImGui::GetFontSize();
    const ImVec2 window = ImGui::GetIO().DisplaySize;
    // At the bottom, over the scene.
    ImGui::SetNextWindowPos({left + away, window.y - away}, ImGuiCond_Always,
                            {0.0f, 1.0f});
    ImGui::Begin("Said", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs);
    viewer::Say(said);
    ImGui::End();
  }

  void Panel::DrawList(const View& view, PanelWishes& wishes) {
    viewer::SayWrapped(view.Title());
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##search", "Search", &search);
    const std::string shown = view.Subject();
    if (ImGui::BeginChild("list", {0.0f, LIST_HEIGHT * ImGui::GetFontSize()},
                          ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY)) {
      DrawNames("Courses", subjects.courses, shown, wishes);
      DrawNames("Models", subjects.models, shown, wishes);
    }
    ImGui::EndChild();
    lastShown = shown;
  }

  void Panel::DrawNames(std::string_view title,
                        const std::vector<std::string>& names,
                        const std::string& shown, PanelWishes& wishes) {
    ImGui::SeparatorText(std::string(title).c_str());
    for (const std::string& name : names) {
      if (!IsFound(name, search)) {
        continue;
      }
      const bool isShown = name == shown;
      if (ImGui::Selectable(name.c_str(), isShown) && !isShown) {
        wishes.subject = name;
      }
      if (isShown && shown != lastShown && !ImGui::IsItemVisible()) {
        ImGui::SetScrollHereY();
      }
    }
  }

  void Panel::DrawDetails(View& view, const DrawnCount& drawn) {
    if (!ImGui::CollapsingHeader("Details", ImGuiTreeNodeFlags_DefaultOpen)) {
      return;
    }
    viewer::Say(std::format("Meshes {}, corners {}, triangles {}", drawn.meshes,
                            drawn.corners, drawn.corners / 3));
    const std::string subject = view.Subject();
    const render::TextureSet set = view.Look().textures;
    if (subject != texturesOf || set != texturesWith) {
      textures = view.ReadTextures();
      texturesOf = subject;
      texturesWith = set;
    }
    if (textures.empty()) {
      viewer::Say("No textures");
    } else if (ImGui::BeginTable(
                   "textures", 3,
                   ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
      for (const UsedTexture& texture : textures) {
        DrawRow(texture);
      }
      ImGui::EndTable();
    }
  }

  void Panel::DrawSaving(PanelWishes& wishes) {
    if (!ImGui::CollapsingHeader("Picture", ImGuiTreeNodeFlags_DefaultOpen)) {
      return;
    }
    ImGui::InputText("Folder", &pictures);
    wishes.savesPicture = ImGui::Button("Save picture");
  }

}  // namespace ace::viewer
