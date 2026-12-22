#include "MadeTexts.hpp"
#include "app/display/PictureFrame.hpp"
#include "app/overlay/StartMessage.hpp"
#include "assets/formats/Picture.hpp"
#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>

using ace::app::PictureFrame;
using ace::app::StartMessage;
using ace::assets::GameText;
using ace::assets::Text;
using ace::render::FlatItem;
using ace::render::Scene;
using Catch::Approx;

namespace {

  // Our own words, each line starting with an H.
  GameText Words() {
    auto texts = ace::tests::MadeTexts();
    texts.at(static_cast<std::size_t>(Text::START_LOADING)) = "Hi there.";
    texts.at(static_cast<std::size_t>(Text::START_WAIT)) = "Hold on...";
    return GameText(texts);
  }

  // How many letters the second line has.
  std::size_t SecondLine(const Scene& scene) {
    const float firstBottom = scene.flats.front().to.bottom;
    return static_cast<std::size_t>(std::ranges::count_if(
        scene.flats,
        [&](const FlatItem& letter) { return letter.to.top > firstBottom; }));
  }

  // As many pixels across a unit as down it.
  PictureFrame Even(float scale) {
    return {.scale = {.across = scale, .down = scale}};
  }

  bool IsWhole(float pixels) {
    return std::abs(pixels - std::round(pixels)) < 0.001f;
  }

}  // namespace

TEST_CASE("the start message is two green lines at the top left") {
  const ace::tests::TestGpu gpu;
  StartMessage message(gpu.Get(), Words());
  const Scene scene = message.Draw(Even(2.0f), 0);
  CHECK(scene.items.empty());
  REQUIRE(!scene.flats.empty());
  float bottom = 0.0f;
  for (const FlatItem& letter : scene.flats) {
    CHECK(letter.tint == ace::render::Color{.green = 1.0f});
    CHECK(letter.to.left >= 15.0f);
    CHECK(letter.to.top >= 15.0f);
    bottom = std::max(bottom, letter.to.bottom);
  }
  // Two rows of 16: the second's capitals stand on the line at 44.
  CHECK(bottom > 44.0f);
  CHECK(bottom <= 48.0f);
}

TEST_CASE("the start message's letters are whole pixels at any scale") {
  const ace::tests::TestGpu gpu;
  StartMessage message(gpu.Get(), Words());
  // How many of the screen's pixels make one of the font's.
  for (const auto [scale, pixel] : {
           std::pair{0.5f, 1.0f},
           {1.0f, 1.0f},
           {1.4f, 1.0f},
           {2.0f, 2.0f},
           {2.25f, 2.0f},
           {3.6f, 4.0f},
           // A window 735 pixels high: 16 units
           // are 24.5 pixels.
           {735.0f / 480.0f, 2.0f},
       }) {
    CAPTURE(scale);
    const Scene scene = message.Draw(Even(scale), StartMessage::SHOWN_FOR);
    REQUIRE(!scene.flats.empty());
    for (const FlatItem& letter : scene.flats) {
      CHECK(IsWhole(letter.to.left * scale));
      CHECK(IsWhole(letter.to.top * scale));
      // Each of the letter's pixels on one of the screen's.
      CHECK((letter.to.right - letter.to.left) * scale ==
            Approx(letter.from.right));
      CHECK((letter.to.bottom - letter.to.top) * scale ==
            Approx(letter.from.bottom));
    }
    // The H that starts each line: 10 of the font's pixels high, the
    // second a row of 16 lower.
    const FlatItem& first = scene.flats.front();
    const auto second = std::ranges::find_if(
        scene.flats, [&](const auto& f) { return f.to.top > first.to.bottom; });
    REQUIRE(second != scene.flats.end());
    CHECK(first.from.bottom == Approx(10.0f * pixel + 2.0f));
    CHECK((second->to.top - first.to.top) * scale == Approx(16.0f * pixel));
    CHECK(second->to.left == first.to.left);
  }
}

TEST_CASE("the start message's dots come one by one while it is shown") {
  const ace::tests::TestGpu gpu;
  StartMessage message(gpu.Get(), Words());
  constexpr std::uint64_t QUARTER = StartMessage::SHOWN_FOR / 4;
  // "Hold on" has 6 letters; the dots of "Hold on..." come later.
  CHECK(SecondLine(message.Draw(Even(1.0f), 0)) == 6);
  CHECK(SecondLine(message.Draw(Even(1.0f), QUARTER - 1)) == 6);
  CHECK(SecondLine(message.Draw(Even(1.0f), QUARTER)) == 7);
  CHECK(SecondLine(message.Draw(Even(1.0f), 2 * QUARTER)) == 8);
  CHECK(SecondLine(message.Draw(Even(1.0f), 3 * QUARTER)) == 9);
  CHECK(SecondLine(message.Draw(Even(1.0f), StartMessage::SHOWN_FOR)) == 9);
  CHECK(SecondLine(message.Draw(Even(1.0f), 10 * StartMessage::SHOWN_FOR)) ==
        9);
}

TEST_CASE("the start message is sharp whatever the window's shape") {
  const ace::tests::TestGpu gpu;
  StartMessage message(gpu.Get(), Words());
  ace::render::PictureRenderer renderer(gpu.Get());
  // At 1001 pixels high the picture is 1335 wide, a little more than 4:3
  // of its height; at 1001 wide, 751 high, a little less.
  for (const auto [isWide, width, height] : {
           std::tuple{false, 1280U, 960U},
           {false, 1400U, 1001U},
           {false, 1001U, 1400U},
           {true, 1920U, 1080U},
           {true, 1367U, 771U},
           {true, 2622U, 1206U},
       }) {
    CAPTURE(isWide, width, height);
    const PictureFrame frame = ace::app::FrameIn(isWide, width, height, {}, {});
    const ace::assets::Picture picture = renderer.Draw(
        message.Draw(frame, StartMessage::SHOWN_FOR), width, height);
    // Every pixel all green or none: a letter's pixel on two of the
    // screen's would leave some partly green.
    std::size_t lit = 0;
    std::size_t blurred = 0;
    for (std::size_t i = 1; i < picture.pixels.size();
         i += ace::assets::Picture::BYTES_PER_PIXEL) {
      const int green = picture.pixels.at(i);
      lit += green >= 248 ? 1 : 0;
      blurred += green > 7 && green < 248 ? 1 : 0;
    }
    CHECK(lit > 0);
    CHECK(blurred == 0);
  }
}

TEST_CASE("the start message stands in the corner of a wide picture") {
  const ace::tests::TestGpu gpu;
  StartMessage message(gpu.Get(), Words());
  const auto left = [&](const PictureFrame& frame) {
    return message.Draw(frame, 0).flats.front().to.left;
  };
  const float usual = left(Even(1.0f));
  constexpr ace::platform::WindowShape SCREEN{.width = 960, .height = 540};
  CHECK(left(ace::app::FrameIn(true, 960, 480, SCREEN, {})) == Approx(usual));
  // Beside a phone's camera, which hides 40 of its points.
  constexpr ace::platform::WindowShape PHONE{
      .width = 960,
      .height = 480,
      .left = 62,
  };
  CHECK(left(ace::app::FrameIn(true, 960, 480, PHONE, {})) ==
        Approx(usual + 40.0f));
}

TEST_CASE("the start message draws nothing in a window with no height") {
  const ace::tests::TestGpu gpu;
  StartMessage message(gpu.Get(), Words());
  CHECK(message.Draw(Even(0.0f), 0).flats.empty());
}

TEST_CASE("the start message stays two seconds") {
  CHECK(StartMessage::SHOWN_FOR == 2'000'000'000);
}
