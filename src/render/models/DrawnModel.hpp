#pragma once

#include "assets/formats/Model.hpp"
#include "assets/formats/TextureFiles.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelLook.hpp"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ace::render {

  // The game's textures on the graphics processor, each brought over once,
  // when it is first needed. The Gpu must outlive it.
  class TextureCache {
  public:
    TextureCache(const Gpu& gpu, const std::filesystem::path& folder);

    // The texture of this name, or none if the game doesn't have it.
    const Texture* Find(std::string_view name);

  private:
    const Gpu* gpu;
    assets::TextureFiles files;
    std::map<std::string, std::unique_ptr<Texture>, std::less<>> textures;
  };

  // One of the game's models, ready to be drawn. The Gpu and the textures
  // must outlive it.
  class DrawnModel {
  public:
    DrawnModel(const Gpu& gpu, const assets::Model& model,
               const ModelLook& modelLook, TextureCache& textures);

    // Adds the model to what a scene shows.
    void AddTo(std::vector<SceneItem>& items, const Placement& placement,
               const std::optional<Fog>& fog = std::nullopt) const;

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
