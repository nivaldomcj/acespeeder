#include "MadeTexts.hpp"
#include "app/StartMessage.hpp"
#include "platform/SystemFont.hpp"
#include "render/TestGpu.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>

TEST_CASE("the start message is two green lines at the top left") {
  const ace::tests::TestGpu gpu;
  using ace::platform::FontName;
  if (!ace::platform::SystemFont(FontName::ARIAL)) {
    SKIP("needs the system's Arial");
  }
  ace::app::StartMessage message(
      gpu.Get(), {}, ace::assets::GameText(ace::tests::MadeTexts()));
  const ace::render::Scene scene = message.Draw(2.0f);
  CHECK(scene.items.empty());
  REQUIRE(!scene.flats.empty());
  float bottom = 0.0f;
  for (const auto& letter : scene.flats) {
    CHECK(letter.tint == ace::render::Color{.green = 1.0f});
    CHECK(letter.to.left >= 15.0f);
    CHECK(letter.to.top >= 15.0f);
    bottom = std::max(bottom, letter.to.bottom);
  }
  CHECK(bottom > 50.0f);
  CHECK(bottom < 62.0f);
}
