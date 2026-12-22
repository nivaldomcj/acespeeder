#include "render/models/ModelLook.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string_view>

using ace::assets::ModelMaterial;
using ace::render::Blend;
using ace::render::Color;
using ace::render::Look;
using ace::render::LookOfModel;
using ace::render::LookOfPart;
using ace::render::ModelLook;
using ace::render::Shading;

TEST_CASE("each model has the shading the original gives it") {
  for (const std::string_view name : {"sky1.x", "ground2.x", "gate1.x"}) {
    INFO(name);
    CHECK(LookOfModel(name).shading == Shading::UNLIT);
    CHECK(LookOfModel(name).blend == Blend::COVER);
  }
  for (const std::string_view name : {"machine1.x", "titbar.x", "title.x"}) {
    INFO(name);
    CHECK(LookOfModel(name).shading == Shading::SMOOTH);
    CHECK(LookOfModel(name).hasGloss);
  }
  CHECK(LookOfModel("door1.x").shading == Shading::FLAT);
  CHECK(LookOfModel("shadow1.x").tint == Color{});
  CHECK(LookOfModel("endroll.x").wireframe);
}

TEST_CASE("effects shine and use the texture of their own name") {
  const ModelLook look = LookOfModel("special.x");
  CHECK(look.blend == Blend::ADD);
  CHECK(look.texture == "special.bmp");
  CHECK(look.swapsTexture);
  CHECK_FALSE(LookOfModel("ring.x").swapsTexture);
}

TEST_CASE("a part shines as its file says unless the game decides") {
  const ModelMaterial material{
      .power = 3.0f,
      .specular = {.red = 0.5f},
      .emissive = {.blue = 0.25f},
  };
  const Look own = LookOfPart(LookOfModel("stage1.x"), material);
  CHECK(own.gloss.power == 3.0f);
  CHECK(own.gloss.specular == material.specular);
  CHECK(own.gloss.emissive == material.emissive);
  CHECK(LookOfPart(LookOfModel("machine1.x"), material).gloss.power == 7.5f);
}
