#include "assets/formats/Model.hpp"

#include "assets/files/TextLines.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <utility>

namespace ace::assets {

  namespace {

    using math::Vector3;

    // Walks through the file word by word. A word is a name, a number, a
    // text with its quotes or a brace; the commas and semicolons between
    // them say nothing that the counts in the file don't say too.
    class Words {
    public:
      Words(std::string_view text, std::string_view fileName)
          : lines(text, fileName) {}

      // The next word, or an empty one at the end of the file.
      std::string_view Peek() {
        constexpr std::string_view GAPS = " \t\r;,";
        constexpr std::string_view WORD_ENDS = " \t\r;,{}";
        while (word.empty()) {
          const std::size_t start = line.find_first_not_of(GAPS);
          if (start == std::string_view::npos) {
            if (!lines.Next()) {
              return {};
            }
            line = lines.Line();
            continue;
          }
          line.remove_prefix(start);
          std::size_t end = 1;
          if (line.front() == '"') {
            end = line.find('"', 1);
            if (end == std::string_view::npos) {
              Fail("a text without its closing quote");
            }
            ++end;
          } else if (line.front() != '{' && line.front() != '}') {
            end = std::min(line.find_first_of(WORD_ENDS), line.size());
          }
          word = line.substr(0, end);
          line.remove_prefix(end);
        }
        return word;
      }

      std::string_view Take() {
        if (Peek().empty()) {
          Fail("the file ends too early");
        }
        return std::exchange(word, {});
      }

      void Expect(std::string_view expected) {
        const std::string_view found = Take();
        if (found != expected) {
          Fail(std::format("expected {}, not {}", expected, found));
        }
      }

      std::size_t TakeCount() {
        const int count = lines.ToInt(Take());
        if (count < 0) {
          Fail("a count below 0");
        }
        return static_cast<std::size_t>(count);
      }

      // Takes a place in a list of this size, counted from 0.
      std::size_t TakeIndex(std::size_t size) {
        const std::size_t index = TakeCount();
        if (index >= size) {
          Fail(std::format("{} points past a list of {}", index, size));
        }
        return index;
      }

      float TakeFloat() {
        return lines.ToFloat(Take());
      }

      [[noreturn]] void Fail(std::string_view why) const {
        lines.Fail(why);
      }

    private:
      TextLines lines;
      std::string_view line;
      std::string_view word;
    };

    // The places of each face's corners in a list.
    using Faces = std::vector<std::vector<std::size_t>>;

    class ModelReader {
    public:
      ModelReader(std::string_view text, std::string_view fileName)
          : words(text, fileName) {}

      Model Read() {
        words.Expect("xof");
        // The version, then the kind: text, or one of the binary ones.
        if (!words.Take().ends_with("txt")) {
          words.Fail("not a model in text form");
        }
        words.Take();
        while (!words.Peek().empty()) {
          const std::string_view kind = words.Take();
          if (kind == "Mesh") {
            ReadMesh();
          } else if (kind == "Material") {
            const std::string_view name = OpenBlock();
            named.insert_or_assign(name, ReadMaterial());
          } else {
            SkipBlock();
          }
        }
        if (model.triangles.empty()) {
          words.Fail("the file has no mesh");
        }
        return std::move(model);
      }

    private:
      // Enters the block that comes next and returns its name, which most
      // don't have.
      std::string_view OpenBlock() {
        const std::string_view name =
            words.Peek() == "{" ? std::string_view() : words.Take();
        words.Expect("{");
        return name;
      }

      void SkipBlock() {
        OpenBlock();
        for (int depth = 1; depth > 0;) {
          const std::string_view word = words.Take();
          if (word == "{") {
            ++depth;
          } else if (word == "}") {
            --depth;
          }
        }
      }

      Color ReadColor() {
        const float red = words.TakeFloat();
        const float green = words.TakeFloat();
        const float blue = words.TakeFloat();
        return {.red = red, .green = green, .blue = blue};
      }

      std::vector<Vector3> ReadVectors() {
        const std::size_t count = words.TakeCount();
        std::vector<Vector3> vectors;
        while (vectors.size() < count) {
          const float x = words.TakeFloat();
          const float y = words.TakeFloat();
          const float z = words.TakeFloat();
          vectors.push_back({.x = x, .y = y, .z = z});
        }
        return vectors;
      }

      // Reads faces whose corners are places in a list of this size.
      Faces ReadFaces(std::size_t listSize) {
        const std::size_t count = words.TakeCount();
        Faces list;
        while (list.size() < count) {
          const std::size_t cornerCount = words.TakeCount();
          if (cornerCount < 3) {
            words.Fail("a face with fewer than 3 corners");
          }
          std::vector<std::size_t>& face = list.emplace_back();
          while (face.size() < cornerCount) {
            face.push_back(words.TakeIndex(listSize));
          }
        }
        return list;
      }

      void ReadMesh() {
        if (!positions.empty()) {
          words.Fail("a second mesh; the game's models have one");
        }
        OpenBlock();
        positions = ReadVectors();
        faces = ReadFaces(positions.size());
        if (faces.empty()) {
          words.Fail("a mesh without faces");
        }
        while (words.Peek() != "}") {
          const std::string_view kind = words.Take();
          if (kind == "MeshNormals") {
            ReadNormals();
          } else if (kind == "MeshTextureCoords") {
            ReadTexturePlaces();
          } else if (kind == "MeshMaterialList") {
            ReadMaterialList();
          } else {
            SkipBlock();
          }
        }
        if (normalFaces.empty() || texturePlaces.empty() ||
            faceMaterials.empty()) {
          words.Fail("a mesh without normals, texture places or materials");
        }
        words.Expect("}");
        for (std::size_t i = 0; i < faces.size(); ++i) {
          AddFace(i);
        }
      }

      void ReadNormals() {
        OpenBlock();
        normals = ReadVectors();
        normalFaces = ReadFaces(normals.size());
        if (!std::ranges::equal(normalFaces, faces, {},
                                &std::vector<std::size_t>::size,
                                &std::vector<std::size_t>::size)) {
          words.Fail("the normals don't fit the faces");
        }
        words.Expect("}");
      }

      void ReadTexturePlaces() {
        OpenBlock();
        if (words.TakeCount() != positions.size()) {
          words.Fail("the texture places don't fit the corners");
        }
        while (texturePlaces.size() < positions.size()) {
          const float u = words.TakeFloat();
          const float v = words.TakeFloat();
          texturePlaces.emplace_back(u, v);
        }
        words.Expect("}");
      }

      void ReadMaterialList() {
        OpenBlock();
        const std::size_t materialCount = words.TakeCount();
        const std::size_t faceCount = words.TakeCount();
        // A single one counts for every face.
        if (faceCount != faces.size() && faceCount != 1) {
          words.Fail("the materials don't fit the faces");
        }
        while (faceMaterials.size() < faceCount) {
          faceMaterials.push_back(words.TakeIndex(materialCount));
        }
        faceMaterials.resize(faces.size(), faceMaterials.front());
        while (model.materials.size() < materialCount) {
          model.materials.push_back(ReadListedMaterial());
        }
        words.Expect("}");
      }

      // A material in the list: the material itself, or the name of one
      // from earlier in the file, in braces.
      ModelMaterial ReadListedMaterial() {
        if (words.Peek() != "{") {
          words.Expect("Material");
          OpenBlock();
          return ReadMaterial();
        }
        words.Expect("{");
        const auto found = named.find(words.Take());
        if (found == named.end()) {
          words.Fail("a material that is not in the file");
        }
        words.Expect("}");
        return found->second;
      }

      ModelMaterial ReadMaterial() {
        ModelMaterial material;
        material.color = ReadColor();
        // Every material of the game is opaque, so nothing keeps this.
        if (words.TakeFloat() != 1.0f) {
          words.Fail("a material that can be seen through");
        }
        material.power = words.TakeFloat();
        material.specular = ReadColor();
        material.emissive = ReadColor();
        while (words.Peek() != "}") {
          if (words.Take() != "TextureFilename") {
            SkipBlock();
            continue;
          }
          OpenBlock();
          const std::string_view name = words.Take();
          if (name.size() < 3 || name.front() != '"') {
            words.Fail("a texture's name that is empty or not in quotes");
          }
          material.texture = name.substr(1, name.size() - 2);
          words.Expect("}");
        }
        words.Expect("}");
        return material;
      }

      void AddFace(std::size_t face) {
        std::vector<ModelCorner> polygon;
        for (std::size_t i = 0; i < faces.at(face).size(); ++i) {
          const std::size_t corner = faces.at(face).at(i);
          const auto [u, v] = texturePlaces.at(corner);
          polygon.push_back({
              .position = positions.at(corner),
              .normal = normals.at(normalFaces.at(face).at(i)),
              .u = u,
              .v = v,
          });
        }
        // All triangles share the first corner, as the original draws them,
        // even where a corner points inwards (docs/formats.md).
        for (std::size_t i = 1; i + 1 < polygon.size(); ++i) {
          model.triangles.push_back({
              .corners = {polygon.front(), polygon.at(i), polygon.at(i + 1)},
              .material = faceMaterials.at(face),
          });
        }
      }

      Words words;
      Model model;
      std::map<std::string_view, ModelMaterial> named;
      std::vector<Vector3> positions;
      Faces faces;
      std::vector<Vector3> normals;
      Faces normalFaces;
      std::vector<std::pair<float, float>> texturePlaces;
      std::vector<std::size_t> faceMaterials;
    };

  }  // namespace

  Model ReadModel(std::string_view text, std::string_view fileName) {
    return ModelReader(text, fileName).Read();
  }

}  // namespace ace::assets
