#include "PlayerFiles.hpp"
#include "Replaced.hpp"
#include "assets/extractor/archive/Sha256.hpp"
#include "assets/files/DataError.hpp"
#include "assets/formats/Model.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using ace::assets::Color;
using ace::assets::DataError;
using ace::assets::Model;
using ace::assets::ModelCorner;
using ace::assets::ModelMaterial;
using ace::assets::ModelTriangle;
using ace::assets::ReadModel;
using ace::assets::extractor::Sha256;
using ace::math::Vector3;
using ace::tests::GameFiles;
using ace::tests::Replaced;
using Catch::Matchers::ContainsSubstring;

namespace {

  // A model of our own with every kind of block the game's files have: a
  // template, a header, a material outside the mesh, and face wraps, which
  // the reader skips.
  //
  // Its faces, seen from the front: a square; an arrow head, whose corner 6
  // points inwards; a triangle; and a shape of 5 corners, where corner 6
  // points inwards too.
  constexpr std::string_view SMALL_MODEL = R"(xof 0303txt 0032
template Vector {
 <00000000-0000-0000-0000-000000000000>
 FLOAT x;
 FLOAT y;
 FLOAT z;
}

Header {
 1; 0; 1;
}

Material Shared {
 0.5;0.25;0.125;1.0;;
 8.0;
 0.1;0.2;0.3;;
 0.4;0.5;0.6;;
}

Mesh Thing {
 8;
 0.0;0.0;0.0;,
 0.0;1.0;0.0;,
 1.0;1.0;0.0;,
 1.0;0.0;0.0;,
 2.0;0.0;0.0;,
 3.0;3.0;0.0;,
 3.0;1.0;0.0;,
 6.0;0.0;0.0;;
 4;
 4;0,1,2,3;,
 4;4,5,7,6;,
 3;0,1,2;,
 5;0,1,5,7,6;;

 MeshMaterialList {
  2;
  4;
  1,
  0,
  0,
  1;;
  Material {
   1.0;1.0;1.0;1.0;;
   2.0;
   0.0;0.0;0.0;;
   0.0;0.0;0.0;;
   TextureFilename {
    "wall.bmp";
   }
  }
  {Shared}
 }

 MeshNormals {
  2;
  0.0;0.0;-1.0;,
  0.0;1.0;0.0;;
  4;
  4;0,0,0,1;,
  4;1,1,1,1;,
  3;0,0,0;,
  5;0,0,0,0,0;;
 }

 MeshFaceWraps {
  4;
  0;;0;;,
  0;;0;;,
  0;;0;;,
  0;;0;;;
 }

 MeshTextureCoords {
  8;
  0.0;1.0;,
  0.0;0.0;,
  1.0;0.0;,
  1.0;1.0;,
  0.4;0.0;,
  0.5;0.0;,
  0.6;0.0;,
  0.7;0.0;;
 }
}
)";

  Model ReadReplaced(std::string_view from, std::string_view to) {
    return ReadModel(Replaced(std::string(SMALL_MODEL), from, to), "small.x");
  }

  // Everything in a model as plain bytes, to compare it with what another
  // program read from the same file.
  class ModelBytes {
  public:
    void Add(const Model& model) {
      for (const ModelMaterial& material : model.materials) {
        Add(material.color);
        Add(material.power);
        Add(material.specular);
        Add(material.emissive);
        bytes.insert(bytes.end(), material.texture.begin(),
                     material.texture.end());
      }
      for (const ModelTriangle& triangle : model.triangles) {
        bytes.push_back(static_cast<std::uint8_t>(triangle.material));
        for (const ModelCorner& corner : triangle.corners) {
          Add(corner.position);
          Add(corner.normal);
          Add(corner.u);
          Add(corner.v);
        }
      }
    }

    [[nodiscard]] const std::vector<std::uint8_t>& Bytes() const {
      return bytes;
    }

  private:
    void Add(float value) {
      const auto bits = std::bit_cast<std::uint32_t>(value);
      for (const unsigned shift : {0U, 8U, 16U, 24U}) {
        bytes.push_back(static_cast<std::uint8_t>(bits >> shift));
      }
    }
    void Add(const Vector3& vector) {
      Add(vector.x);
      Add(vector.y);
      Add(vector.z);
    }
    void Add(const Color& color) {
      Add(color.red);
      Add(color.green);
      Add(color.blue);
    }

    std::vector<std::uint8_t> bytes;
  };

}  // namespace

TEST_CASE("a model is read as materials and triangles") {
  const Model model = ReadModel(SMALL_MODEL, "small.x");

  REQUIRE(model.materials.size() == 2);
  CHECK(model.materials.at(0) ==
        ModelMaterial{
            .color = {.red = 1.0f, .green = 1.0f, .blue = 1.0f},
            .power = 2.0f,
            .texture = "wall.bmp",
        });
  CHECK(model.materials.at(1) ==
        ModelMaterial{
            .color = {.red = 0.5f, .green = 0.25f, .blue = 0.125f},
            .power = 8.0f,
            .specular = {.red = 0.1f, .green = 0.2f, .blue = 0.3f},
            .emissive = {.red = 0.4f, .green = 0.5f, .blue = 0.6f},
        });

  REQUIRE(model.triangles.size() == 8);
  const Vector3 front{.z = -1.0f};
  const ModelCorner first{.normal = front, .v = 1.0f};
  const ModelCorner third{
      .position = {.x = 1.0f, .y = 1.0f},
      .normal = front,
      .u = 1.0f,
  };
  CHECK(model.triangles.at(0) ==
        ModelTriangle{
            .corners = {first,
                        ModelCorner{.position = {.y = 1.0f}, .normal = front},
                        third},
            .material = 1,
        });
  CHECK(model.triangles.at(1) == ModelTriangle{
                                     .corners = {first, third,
                                                 ModelCorner{
                                                     .position = {.x = 1.0f},
                                                     .normal = {.y = 1.0f},
                                                     .u = 1.0f,
                                                     .v = 1.0f,
                                                 }},
                                     .material = 1,
                                 });
}

TEST_CASE("a face's triangles share its first corner") {
  const Model model = ReadModel(SMALL_MODEL, "small.x");
  // The shape of 5 corners: 0, 1, 5, 7 and 6.
  const std::array<Vector3, 5> shape{
      {
          {},
          {.y = 1.0f},
          {.x = 3.0f, .y = 3.0f},
          {.x = 6.0f},
          {.x = 3.0f, .y = 1.0f},
      },
  };
  for (std::size_t i = 0; i < 3; ++i) {
    INFO("triangle " << i);
    const ModelTriangle& triangle = model.triangles.at(5 + i);
    CHECK(triangle.corners.at(0).position == shape.at(0));
    CHECK(triangle.corners.at(1).position == shape.at(i + 1));
    CHECK(triangle.corners.at(2).position == shape.at(i + 2));
    CHECK(triangle.material == 1);
  }
  CHECK(model.triangles.at(4).material == 0);
}

TEST_CASE("how a model's text is laid out doesn't matter") {
  const Model model = ReadModel(SMALL_MODEL, "small.x");
  std::string windows;
  std::string oneSpace;
  for (const char c : SMALL_MODEL) {
    windows += c == '\n' ? "\r\n" : std::string(1, c);
    oneSpace += c == '\n' ? ' ' : c;
  }
  CHECK(ReadModel(windows, "small.x") == model);
  CHECK(ReadModel(oneSpace, "small.x") == model);
}

TEST_CASE("one material can count for every face") {
  const Model model = ReadReplaced("4;\n  1,\n  0,\n  0,\n  1;;", "1;\n  1;;");
  for (const ModelTriangle& triangle : model.triangles) {
    CHECK(triangle.material == 1);
  }
}

TEST_CASE("a damaged model is refused, with the place") {
  // Cut after any line but the last, it is refused.
  for (std::size_t end = SMALL_MODEL.find('\n'); end + 1 < SMALL_MODEL.size();
       end = SMALL_MODEL.find('\n', end + 1)) {
    CHECK_THROWS_AS(ReadModel(SMALL_MODEL.substr(0, end), "cut.x"), DataError);
  }
  CHECK_THROWS_WITH(ReadReplaced("4;0,1,2,3", "4;0,1,2,8"),
                    ContainsSubstring("small.x, line 31"));
  const std::vector<std::array<std::string_view, 2>> damages{
      {"xof", "abc"},
      {"0303txt", "0303bin"},
      {"1.0;1.0;0.0", "1.0;nan;0.0"},
      {"4;0,1,2,3", "2;0,1"},
      {"4;0,1,2,3", "-4;0,1,2,3"},
      {"4;0,1,2,3", "3;0,1,2"},
      {"4;0,0,0,1", "4;0,0,0,2"},
      {"4;0,0,0,1", "3;0,0,0"},
      {"  2;\n  4;\n  1,", "  2;\n  5;\n  1,\n  1,"},
      {"  1,\n  0,", "  2,\n  0,"},
      {"  2;\n  4;\n  1,", "  3;\n  4;\n  1,"},
      {"{Shared}", "{Other}"},
      {"0.5;0.25;0.125;1.0", "0.5;0.25;0.125;0.9"},
      {"\"wall.bmp\"", "wall.bmp"},
      {"\"wall.bmp\"", "\"\""},
      {"\"wall.bmp\"", "\"wall.bmp"},
      {"  8;\n  0.0;1.0;", "  7;\n  0.0;1.0;"},
      {"MeshNormals", "Other"},
      {"MeshTextureCoords", "Other"},
      {"MeshMaterialList", "Other"},
      {"Mesh Thing", "Other Thing"},
  };
  for (const auto& [from, to] : damages) {
    INFO(from << " -> " << to);
    CHECK_THROWS_AS(ReadReplaced(from, to), DataError);
  }
  std::string twice(SMALL_MODEL);
  twice += SMALL_MODEL.substr(SMALL_MODEL.find("Mesh Thing"));
  CHECK_THROWS_WITH(ReadModel(twice, "twice.x"),
                    ContainsSubstring("a second mesh"));
  CHECK_THROWS_WITH(ReadModel("xof 0303txt 0032 Mesh { 1; 0;0;0;; 0; "
                              "MeshMaterialList { 0; 0; } }",
                              "empty.x"),
                    ContainsSubstring("a mesh without faces"));
}

TEST_CASE("a texture's name can hold spaces and braces") {
  const Model model = ReadReplaced("wall.bmp", "my {wall}; 2.bmp");
  CHECK(model.materials.at(0).texture == "my {wall}; 2.bmp");
}

TEST_CASE("all 57 models of the game are read") {
  ModelBytes all;
  std::size_t models = 0;
  std::size_t triangles = 0;
  std::size_t materials = 0;
  float shortest = 1.0f;
  for (const auto& [name, content] : GameFiles(".x")) {
    const std::string text(content.begin(), content.end());
    const Model model = ReadModel(text, name);
    all.Add(model);
    ++models;
    // A corner without a normal would be black where light falls on it.
    for (const ModelTriangle& triangle : model.triangles) {
      for (const ModelCorner& corner : triangle.corners) {
        shortest = std::min(shortest, Length(corner.normal));
      }
    }
    triangles += model.triangles.size();
    materials += model.materials.size();
  }
  CHECK(models == 57);
  CHECK(triangles == 3502);
  CHECK(materials == 78);
  CHECK(shortest > 0.99f);
  // The same values a separate reader, written in Python, finds.
  CHECK(Sha256(all.Bytes()) ==
        "dfd04b06dc02eb94b6b4821ee14065033e4c5dd7f81163a30ad70167fc56cdcb");
}
