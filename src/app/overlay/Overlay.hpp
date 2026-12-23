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
    LARGE_DIGITS,
    SMALL_DIGITS,
    // The stroke between two numbers.
    SIGNS,
    // Time, Pos and Lap.
    LABELS,
    // The word before the machines left.
    MACHINES,
    POWER,
    MENU_TITLES,
    // These shine: the game's name, a race's big words and the bars of the
    // machines' page.
    NAME,
    WORDS,
    BARS,
  };
  constexpr int SHEETS = 10;

  // A part of a sheet on the screen.
  struct SheetPart {
    Sheet sheet = Sheet::LARGE_DIGITS;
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

  struct Overlay {
    std::vector<SheetPart> pictures;
    std::vector<render::TextLine> lines;
  };

  // A text that names a stage, counted from 0, and maybe a course of it. The
  // remix's stages count from 1 again, with Remix where the original's words
  // have Stage.
  std::string StageText(const assets::GameText& texts, assets::Text key,
                        int stage, std::optional<int> course = std::nullopt);

  // Writes the pictures a second into the bottom right corner of the room,
  // where no screen has anything.
  void AddFrameRate(Overlay& overlay, int rate, const Room& room = {});

  // Each shows its screen part of the way (0 to 1) from the last tick but one
  // to the last. What the original has at its picture's sides goes along to
  // those of the frame's room; everything else stays in the middle.

  // record: the course's best times, as they were before this race.
  Overlay RaceOverlay(const game::RaceScreen& race, const game::Course& course,
                      const game::RaceSetup& setup,
                      const game::CourseRecord& record,
                      const assets::GameText& texts, float part,
                      const PictureFrame& frame = {});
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
