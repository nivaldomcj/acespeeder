#include "render/models/DrawnModel.hpp"

#include "assets/files/Files.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace ace::render {

  namespace {

    // Direct3D's Retained Mode counts v from the bottom row of a texture
    // that a model names. For the game's own textures it is the top one, as
    // for us.
    std::vector<Vertex> CornersOf(const assets::Model& model,
                                  std::size_t material, const ModelLook& look,
                                  Palette palette) {
      const bool ownTexture = !look.texture.empty();
      const Color& own = model.materials.at(material).color;
      const Color color = palette == Palette::GREYS ? GreyOf(own) : own;
      std::vector<Vertex> corners;
      for (const assets::ModelTriangle& triangle : model.triangles) {
        if (triangle.material != material) {
          continue;
        }
        for (const assets::ModelCorner& corner : triangle.corners) {
          Vertex& added = corners.emplace_back(Vertex{
              .position = corner.position,
              .normal = corner.normal,
              .u = corner.u,
              .v = ownTexture ? corner.v : 1.0f - corner.v,
              .color = color,
          });
          if (look.swapsTexture) {
            std::swap(added.u, added.v);
          }
        }
      }
      return corners;
    }

  }  // namespace

  TextureCache::TextureCache(const Gpu& gpu,
                             const std::filesystem::path& folder)
      : gpu(&gpu), files(folder) {}

  const Texture* TextureCache::Find(std::string_view name, Arrange arrange,
                                    Texture::Sizes sizes) {
    const std::tuple key(std::string(name), arrange, sizes);
    auto found = textures.find(key);
    if (found == textures.end()) {
      std::unique_ptr<Texture> texture;
      if (const auto picture = Read(name)) {
        texture = std::make_unique<Texture>(
            *gpu, arrange == nullptr ? *picture : arrange(*picture), sizes);
      }
      found = textures.emplace(key, std::move(texture)).first;
    }
    return found->second.get();
  }

  std::optional<assets::Picture> TextureCache::Read(
      std::string_view name) const {
    const auto file = files.Find(name);
    if (!file) {
      return std::nullopt;
    }
    return assets::ReadPicture(assets::ReadFile(*file), name);
  }

  DrawnModel::DrawnModel(const Gpu& gpu, const assets::Model& model,
                         const ModelLook& modelLook, TextureCache& textures,
                         Palette palette) {
    const TextureCache::Arrange arrange =
        palette == Palette::GREYS ? assets::InGreys : nullptr;
    math::Vector3 low = model.triangles.front().corners.front().position;
    math::Vector3 high = low;
    for (std::size_t i = 0; i < model.materials.size(); ++i) {
      const assets::ModelMaterial& material = model.materials.at(i);
      const std::vector<Vertex> corners =
          CornersOf(model, i, modelLook, palette);
      if (corners.empty()) {
        continue;
      }
      const std::string& texture =
          modelLook.texture.empty() ? material.texture : modelLook.texture;
      parts.push_back({
          .mesh = Mesh(gpu, corners),
          .texture =
              texture.empty() ? nullptr : textures.Find(texture, arrange),
          .look = LookOfPart(modelLook, material),
      });
      const Box& bounds = parts.back().mesh.Bounds();
      low = {
          .x = std::min(low.x, bounds.low.x),
          .y = std::min(low.y, bounds.low.y),
          .z = std::min(low.z, bounds.low.z),
      };
      high = {
          .x = std::max(high.x, bounds.high.x),
          .y = std::max(high.y, bounds.high.y),
          .z = std::max(high.z, bounds.high.z),
      };
    }
    middle = 0.5f * (low + high);
    radius = 0.5f * Length(high - low);
  }

  void DrawnModel::AddTo(std::vector<SceneItem>& items,
                         const Placement& placement,
                         const std::optional<Fog>& fog) const {
    for (const Part& part : parts) {
      SceneItem& item = items.emplace_back(SceneItem{
          .mesh = &part.mesh,
          .texture = part.texture,
          .placement = placement,
          .look = part.look,
      });
      item.look.fog = fog;
    }
  }

  const math::Vector3& DrawnModel::Middle() const {
    return middle;
  }

  float DrawnModel::Radius() const {
    return radius;
  }

}  // namespace ace::render
