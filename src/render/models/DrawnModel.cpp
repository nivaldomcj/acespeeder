#include "render/models/DrawnModel.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace ace::render {

  namespace {

    // The way a triangle faces, or its first corner's where it has no area.
    math::Vector3 FrontOf(const assets::ModelTriangle& triangle) {
      const auto& [a, b, c] = triangle.corners;
      const math::Vector3 front =
          Cross(b.position - a.position, c.position - a.position);
      const float length = Length(front);
      return length > 0.0f ? 1.0f / length * front : a.normal;
    }

    // At a round edge a corner's normal leans away from its triangle's front,
    // but never by more than 60 degrees. Four faces of the game's build5.x
    // have normals that point along them or the other way, which doesn't show
    // in the original: it never lights the models of the course.
    constexpr float MOST_LEANING = 0.5f;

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
        const math::Vector3 front = FrontOf(triangle);
        for (const assets::ModelCorner& corner : triangle.corners) {
          const bool isRight = look.shading != Shading::UNLIT ||
                               Dot(corner.normal, front) > MOST_LEANING;
          Vertex& added = corners.emplace_back(Vertex{
              .position = corner.position,
              .normal = isRight ? corner.normal : front,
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

    // None if it is no picture: only the original's have to be there.
    std::optional<assets::Picture> ReadMade(const std::filesystem::path& file,
                                            std::string_view name) {
      try {
        return assets::ReadPicture(assets::ReadFile(file), name);
      } catch (const assets::DataError&) {
        return std::nullopt;
      }
    }

  }  // namespace

  TextureCache::TextureCache(const Gpu& gpu,
                             const std::filesystem::path& folder,
                             const std::filesystem::path& enlarged)
      : gpu(&gpu), files(folder) {
    if (enlarged.empty()) {
      return;
    }
    // Asked for as any of the game's files, for on Android they are inside
    // the app, where the system knows of no folder.
    try {
      this->enlarged.emplace(enlarged);
    } catch (const assets::DataError&) {
      this->enlarged.reset();
    }
  }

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

  const Texture* TextureCache::FindAdded(std::string_view name) {
    auto found = added.find(name);
    if (found == added.end()) {
      std::unique_ptr<Texture> texture;
      if (const auto picture = ReadAdded(name)) {
        texture =
            std::make_unique<Texture>(*gpu, *picture, Texture::Sizes::ALL);
      }
      found = added.emplace(name, std::move(texture)).first;
    }
    return found->second.get();
  }

  const Texture* TextureCache::FindMade(
      std::string_view name, const std::function<assets::Picture()>& make) {
    auto found = made.find(name);
    if (found == made.end()) {
      found = made.emplace(name, std::make_unique<Texture>(*gpu, make(),
                                                           Texture::Sizes::ALL))
                  .first;
    }
    return found->second.get();
  }

  std::optional<assets::Picture> TextureCache::ReadAdded(
      std::string_view name) const {
    const auto file =
        enlarged && !files.Find(name) ? enlarged->Find(name) : std::nullopt;
    return file ? ReadMade(*file, name) : std::nullopt;
  }

  std::optional<assets::Picture> TextureCache::Read(
      std::string_view name) const {
    const auto file = files.Find(name);
    if (!file) {
      return std::nullopt;
    }
    assets::Picture original =
        assets::ReadPicture(assets::ReadFile(*file), name);
    const auto larger = enlarged ? enlarged->Find(name) : std::nullopt;
    if (!larger) {
      return original;
    }
    auto picture = ReadMade(*larger, name);
    const bool fits = picture && assets::IsEnlargementOf(*picture, original);
    return fits ? std::move(picture) : std::move(original);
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

  void DrawnModel::AddTo(std::vector<Caster>& casters,
                         const Placement& placement) const {
    for (const Part& part : parts) {
      casters.push_back({.mesh = &part.mesh, .placement = placement});
    }
  }

  const math::Vector3& DrawnModel::Middle() const {
    return middle;
  }

  float DrawnModel::Radius() const {
    return radius;
  }

}  // namespace ace::render
