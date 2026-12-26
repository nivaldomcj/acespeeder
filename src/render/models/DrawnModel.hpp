#pragma once

#include "assets/formats/Model.hpp"
#include "assets/formats/Picture.hpp"
#include "assets/formats/TextureFiles.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelLook.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace ace::render {

  // The game's textures on the graphics processor, each brought over once,
  // when it is first needed. The Gpu must outlive it.
  class TextureCache {
  public:
    // enlarged: a folder with the same pictures, or some of them, a whole
    // number of times as large, which are used instead. It doesn't have to
    // be there, and one that doesn't fit is passed over.
    TextureCache(const Gpu& gpu, const std::filesystem::path& folder,
                 const std::filesystem::path& enlarged = {});

    // Makes the texture of a picture that isn't used as it is in its file.
    using Arrange = assets::Picture (*)(const assets::Picture&);

    // The texture of this name, or none if the game doesn't have it.
    const Texture* Find(std::string_view name, Arrange arrange = nullptr,
                        Texture::Sizes sizes = Texture::Sizes::ALL);

    // One that the enlarged folder has and the original doesn't, or none.
    const Texture* FindAdded(std::string_view name);

    // One that the port makes itself, only when it is first asked for.
    const Texture* FindMade(std::string_view name,
                            const std::function<assets::Picture()>& make);

    // The picture itself, read anew each time, and the same for an added one.
    [[nodiscard]] std::optional<assets::Picture> Read(
        std::string_view name) const;
    [[nodiscard]] std::optional<assets::Picture> ReadAdded(
        std::string_view name) const;

  private:
    const Gpu* gpu;
    assets::TextureFiles files;
    std::optional<assets::TextureFiles> enlarged;
    std::map<std::tuple<std::string, Arrange, Texture::Sizes>,
             std::unique_ptr<Texture>>
        textures;
    std::map<std::string, std::unique_ptr<Texture>, std::less<>> added;
    std::map<std::string, std::unique_ptr<Texture>, std::less<>> made;
  };

  // The colors a model is drawn in: its own, or greys as light as those.
  enum class Palette : std::uint8_t { OWN, GREYS };

  // One of the game's models, ready to be drawn. The Gpu and the textures
  // must outlive it.
  class DrawnModel {
  public:
    DrawnModel(const Gpu& gpu, const assets::Model& model,
               const ModelLook& modelLook, TextureCache& textures,
               Palette palette = Palette::OWN);

    // Adds the model to what a scene shows.
    void AddTo(std::vector<SceneItem>& items, const Placement& placement,
               const std::optional<Fog>& fog = std::nullopt) const;

    // Adds it to what throws shadows.
    void AddTo(std::vector<Caster>& casters, const Placement& placement) const;

    // The middle of the model and how far it reaches from there.
    [[nodiscard]] const math::Vector3& Middle() const;
    [[nodiscard]] float Radius() const;

  private:
    // The triangles of one material.
    struct Part {
      Mesh mesh;
      const Texture* texture = nullptr;
      Look look;
    };

    std::vector<Part> parts;
    math::Vector3 middle;
    float radius = 0.0f;
  };

}  // namespace ace::render
