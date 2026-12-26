#pragma once

#include "app/display/PictureFrame.hpp"
#include "assets/formats/GameText.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"
#include "game/screens/ClosingScreen.hpp"
#include "game/screens/CourseDemoScreen.hpp"
#include "game/screens/MenuScreen.hpp"
#include "game/screens/RaceScreen.hpp"
#include "render/gpu/Scene.hpp"
#include "render/text/Text.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The flat pictures and the words over a screen's scene, as plain lists:
// what shows, where and when, in the original's units.
namespace ace::app {

  // The game's flat pictures, each a file with one or more cells.
  enum class Sheet : std::uint8_t {
    POWER,
    // These shine: the game's name, a race's big words and the bars of the
    // machines' page.
    NAME,
    WORDS,
    BARS,
  };
  constexpr int SHEETS = 4;

  // A part of a sheet on the screen.
  struct SheetPart {
    Sheet sheet = Sheet::POWER;
    render::Rectangle from;
    render::Rectangle to;
    // Of one that shines.
    float brightness = 1.0f;
    // How much farther right its top is than its bottom.
    float lean = 0.0f;

    bool operator==(const SheetPart&) const = default;
  };

  // The same, as large on the screen as in its sheet.
  SheetPart At(Sheet sheet, const render::Rectangle& from, float x, float y);

  // Of the race's numbers, and the player's machine on the map: the
  // original's pictures of numbers have it.
  constexpr render::Color NUMBERS_COLOR{
      .red = 1.0f,
      .green = 128.0f / 255.0f,
      .blue = 64.0f / 255.0f,
  };

  // Whether a chosen answer is marked at this time on its screen's clock: it
  // blinks.
  bool IsMarkedAt(double time);

  // A word where the original has a picture of one, or of a number.
  struct PicturedWord {
    std::string text;
    float x = 0.0f;
    // The line its letters stand on.
    float line = 0.0f;
    // How high its capitals are.
    float height = 0.0f;
    render::Color color = render::WHITE;
    render::Align align = render::Align::CENTER;
  };

  // The same in the game's font: upright, and as wide as in those pictures.
  render::TextLine LineFor(const PicturedWord& word);

  struct Overlay {
    std::vector<SheetPart> pictures;
    // They are drawn with a dark edge, whatever they say of it here.
    std::vector<render::TextLine> lines;
  };

  // A text that names a stage, counted from 0, and maybe a course of it. The
  // remix's stages count from 1 again, with Remix where the original's words
  // have Stage.
  std::string StageText(const assets::GameText& texts, assets::Text key,
                        int stage, std::optional<int> course = std::nullopt);

  // How far behind the machine a race's camera is (Options::cameraView).
  std::string_view CameraViewText(int view);

  // The power left in whole percent: 100 only while none is lost, and 0 only
  // when none is left.
  std::string PowerText(float power);

  // Each shows its screen part of the way (0 to 1) from the last tick but one
  // to the last. What the original has at its picture's sides goes along to
  // those of the frame's room; everything else stays in the middle.

  // save: with the course's best times as they were before this race.
  Overlay RaceOverlay(const game::RaceScreen& race, const game::Course& course,
                      const game::RaceSetup& setup, const game::SaveData& save,
                      const assets::GameText& texts, float part,
                      const PictureFrame& frame = {});
  // All that a race's display ever writes, wherever it stands.
  Overlay RaceLetters(const assets::GameText& texts);
  Overlay MenuOverlay(const game::MenuScreen& menu,
                      const game::CourseSet& replays,
                      const game::SaveData& save, const assets::GameText& texts,
                      float part);
  Overlay DemoOverlay(const game::CourseDemoScreen& demo,
                      const game::CourseNumber& number,
                      const assets::GameText& texts, float part,
                      const PictureFrame& frame = {});
  Overlay ClosingOverlay(const game::ClosingScreen& closing,
                         const assets::GameText& texts);

}  // namespace ace::app
