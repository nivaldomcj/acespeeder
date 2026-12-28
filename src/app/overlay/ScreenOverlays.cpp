#include "app/display/WindowSize.hpp"
#include "app/overlay/GlowingWords.hpp"
#include "app/overlay/Overlay.hpp"
#include "game/base/Ticks.hpp"
#include "game/player/Quality.hpp"
#include "render/text/TekturFont.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The words over the screens around the races. Original: 0x423c30 (menu),
// 0x417270 (course demo) and 0x40f820 (closing).
namespace ace::app {

  namespace {

    using assets::GameText;
    using assets::Text;
    using game::MenuScreen;
    using render::Align;
    using render::Color;
    using render::TextLine;
    using render::WHITE;

    constexpr float MIDDLE = render::SCREEN_WIDTH / 2.0f;
    constexpr Color BLUE{.red = 0.5f, .green = 0.5f, .blue = 1.0f};

    // The texts of one kind follow each other.
    Text Following(Text first, int number) {
      return static_cast<Text>(static_cast<int>(first) + number);
    }

    Text RankText(game::Rank rank) {
      return Following(Text::RANK_A, static_cast<int>(rank));
    }

    TextLine Centered(const std::string& text, float y, float size,
                      const Color& color = WHITE) {
      return {
          .text = text,
          .x = MIDDLE,
          .y = y,
          .size = size,
          .color = color,
          .align = Align::CENTER,
      };
    }

    // What to do on a page, at its foot.
    TextLine Help(const std::string& text) {
      return Centered(text, 390.0f, 12.0f);
    }

    // What is chosen, large.
    TextLine ChosenName(const std::string& text) {
      return Centered(text, 300.0f, 32.0f);
    }

    // Why the button does nothing.
    TextLine Hindrance(const std::string& text) {
      return Centered(text, 220.0f, 10.0f, BLUE);
    }

    // What a page is for, at its top.
    TextLine PageTitle(const std::string& text) {
      return LineFor({
          .text = text,
          .x = MIDDLE,
          .line = 126.0f,
          .height = 32.0f,
          .color = {.red = 1.0f, .green = 1.0f},
      });
    }

    // The original has Setting for the mode and Option Setting on its page.
    constexpr std::string_view SETTINGS = "Settings";
    // The pages behind it and the rows that lead there, all ours. The last
    // leads to a question.
    constexpr std::string_view GRAPHICS = "Graphics";
    constexpr std::string_view SCREEN = "Screen";
    constexpr std::string_view SOUND_AND_CONTROLS = "Sound and Controls";
    constexpr std::string_view DELETE_SAVE = "Delete Saved Game";

    std::string_view TitleOf(MenuScreen::SettingsPage page) {
      using SettingsPage = MenuScreen::SettingsPage;
      switch (page) {
        case SettingsPage::LIST:
          return SETTINGS;
        case SettingsPage::GRAPHICS:
          return GRAPHICS;
        case SettingsPage::SCREEN:
          return SCREEN;
        case SettingsPage::SOUND_AND_CONTROLS:
          return SOUND_AND_CONTROLS;
      }
    }

    // Where the title stands when it and the lines under it, the last of them
    // so far below it, are to be in the middle of the settings' board.
    constexpr float TitleOnBoard(float toLast) {
      constexpr float BOARD_MIDDLE = 241.0f;
      // From a line's place to the middle of its letters.
      constexpr float LETTERS = 13.0f;
      return BOARD_MIDDLE - LETTERS - toLast / 2.0f;
    }

    std::string ModeText(MenuScreen::Choice choice, const GameText& texts) {
      using Choice = MenuScreen::Choice;
      switch (choice) {
        case Choice::RACING:
          return texts.Get(Text::MENU_MODE_RACING);
        case Choice::PRACTICE:
          return texts.Get(Text::MENU_MODE_PRACTICE);
        case Choice::REPLAY:
          return texts.Get(Text::MENU_MODE_REPLAY);
        case Choice::SETTINGS:
          return std::string(SETTINGS);
        case Choice::EXIT:
          return texts.Get(Text::MENU_MODE_EXIT);
      }
    }

    void AddMachinePage(Overlay& overlay, int machine, const GameText& texts) {
      // How fast each machine is, how well it steers and how far it jumps,
      // out of 100, as the page shows it; all of them really steer alike.
      // Original: 0x44c030, 0x44c050 and 0x44c070, from 0 to 1.
      constexpr std::array<std::array<int, game::MACHINES>, 3> VALUES{
          {
              {80, 40, 60, 100, 30, 70, 50, 90},
              {70, 90, 60, 30, 100, 80, 50, 40},
              {70, 40, 80, 60, 90, 30, 50, 100},
          },
      };
      constexpr Color GREY{.red = 0.9f, .green = 0.9f, .blue = 0.9f};
      overlay.lines.push_back(PageTitle("Machine Select"));
      overlay.lines.push_back(Help(texts.Get(Text::MENU_MACHINE_HELP)));
      overlay.lines.push_back({
          .text = texts.Get(Following(Text::MACHINE_1, machine)),
          .x = 310.0f,
          .y = 300.0f,
          .size = 32.0f,
          .align = Align::RIGHT,
      });
      constexpr int BARS = 3;
      for (int bar = 0; bar < BARS; ++bar) {
        const int value = VALUES.at(static_cast<std::size_t>(bar))
                              .at(static_cast<std::size_t>(machine));
        overlay.pictures.push_back(MachineBar(bar, value));
        const TextLine label{
            .text = texts.Get(Following(Text::MACHINE_SPEED, bar)),
            .x = 330.0f,
            .y = 300.0f + static_cast<float>(bar) * 20.0f,
            .size = 9.0f,
            .color = GREY,
        };
        overlay.lines.push_back(label);
        // Ours: the original has the bar alone.
        TextLine number = label;
        number.text = std::format("{}", value);
        number.x = 520.0f;
        number.align = Align::RIGHT;
        overlay.lines.push_back(number);
      }
    }

    std::string OnOrOff(bool isOn, const GameText& texts) {
      // The original's other settings have no ON.
      return isOn ? "ON" : texts.Get(Text::OPTION_OFF);
    }

    // The size picked, in the original's words where it is one of its own, or
    // the one the window has now.
    std::string SizeText(const game::Options& options, const GameText& texts) {
      if (!options.ownSize && !options.widePicture) {
        return texts.Get(
            Following(Text::OPTION_SCREEN_320, options.chosenScreenSize));
      }
      const WindowSize size = options.ownSize.value_or(SizeOf(options));
      return std::format("{}x{}", size.width, size.height);
    }

    std::string_view QualityText(const game::Graphics& graphics) {
      switch (QualityOf(graphics)) {
        case game::Quality::ORIGINAL:
          return "ORIGINAL";
        case game::Quality::LOW:
          return "LOW";
        case game::Quality::MEDIUM:
          return "MEDIUM";
        case game::Quality::HIGH:
          return "HIGH";
        case game::Quality::ULTRA:
          return "ULTRA";
        case game::Quality::CUSTOM:
          return "CUSTOM";
      }
    }

    std::string ShadowsText(game::Shadows shadows, const GameText& texts) {
      switch (shadows) {
        case game::Shadows::OFF:
          return texts.Get(Text::OPTION_OFF);
        case game::Shadows::LEGACY:
          return "LEGACY";
        case game::Shadows::SOFT:
          return "SOFT";
        case game::Shadows::MACHINES:
          return "MACHINES";
        case game::Shadows::EVERYTHING:
          return "EVERYTHING";
      }
    }

    std::string SpeedEffectsText(game::SpeedEffects effects,
                                 const GameText& texts) {
      switch (effects) {
        case game::SpeedEffects::OFF:
          return texts.Get(Text::OPTION_OFF);
        case game::SpeedEffects::SOFT:
          return "SOFT";
        case game::SpeedEffects::STRONG:
          return "STRONG";
      }
    }

    // What a row of the settings is called: in the original's word where that
    // still says what it is.
    std::string LabelOf(MenuScreen::SettingRow row, const GameText& texts) {
      using SettingRow = MenuScreen::SettingRow;
      switch (row) {
        case SettingRow::TO_GRAPHICS:
          return std::string(GRAPHICS);
        case SettingRow::TO_SCREEN:
          return std::string(SCREEN);
        case SettingRow::TO_SOUND_AND_CONTROLS:
          return std::string(SOUND_AND_CONTROLS);
        case SettingRow::DELETE_SAVE:
          return std::string(DELETE_SAVE);
        case SettingRow::QUALITY:
          return "Quality";
        case SettingRow::TEXTURES:
          return "Textures";
        case SettingRow::SKY_LIGHT:
          return "Sky Light";
        case SettingRow::REFLECTIONS:
          return "Reflections";
        case SettingRow::SHADOWS:
          return "Shadows";
        case SettingRow::SPEED_EFFECTS:
          return "Speed Effects";
        case SettingRow::SMOOTHING:
          return "Smooth Edges";
        case SettingRow::GLOW:
          return "Glow";
        case SettingRow::SKY:
          return "Sky";
        case SettingRow::SCENERY:
          return "Scenery";
        case SettingRow::SEARCHLIGHTS:
          return "Searchlights";
        case SettingRow::DISPLAY:
          return "Display";
        case SettingRow::SCREEN_SIZE:
          return texts.Get(Text::OPTION_SCREEN);
        case SettingRow::START_MAXIMIZED:
          return "Start Maximized";
        case SettingRow::PICTURE:
          return "Picture";
        case SettingRow::CAMERA:
          return "Camera";
        case SettingRow::MAP:
          return "Map";
        case SettingRow::SKIP_INTRO:
          return "Skip Intro";
        case SettingRow::MUSIC:
          return "Music";
        case SettingRow::SOUND_EFFECTS:
          return "Sound Effects";
        case SettingRow::VIBRATION:
          return "Vibration";
      }
    }

    // What came of deleting the saved game, if anything.
    std::string_view DeletionText(MenuScreen::Deletion deletion) {
      switch (deletion) {
        case MenuScreen::Deletion::DONE:
          return "DONE";
        case MenuScreen::Deletion::PARTLY:
          return "NOT ALL";
        default:
          return "";
      }
    }

    // How it is set, or nothing for a row that only leads somewhere.
    std::string ValueOf(MenuScreen::SettingRow row, const MenuScreen& menu,
                        const game::Options& options, const GameText& texts) {
      using SettingRow = MenuScreen::SettingRow;
      const game::Graphics& graphics = options.graphics;
      const game::Detail detail = DetailOf(graphics);
      switch (row) {
        case SettingRow::TO_SCREEN:
        case SettingRow::TO_SOUND_AND_CONTROLS:
          return "";
        case SettingRow::DELETE_SAVE:
          return std::string(DeletionText(menu.CurrentDeletion()));
        case SettingRow::TO_GRAPHICS:
        case SettingRow::QUALITY:
          return std::string(QualityText(options.graphics));
        case SettingRow::TEXTURES:
          return graphics.enlargedTextures ? "ENLARGED" : "ORIGINAL";
        case SettingRow::SKY_LIGHT:
          return OnOrOff(graphics.skyLight, texts);
        case SettingRow::REFLECTIONS:
          return OnOrOff(graphics.reflections, texts);
        case SettingRow::SHADOWS:
          return ShadowsText(graphics.shadows, texts);
        case SettingRow::SPEED_EFFECTS:
          return SpeedEffectsText(graphics.speedEffects, texts);
        case SettingRow::SMOOTHING:
          return graphics.smoothing == 0
                     ? texts.Get(Text::OPTION_OFF)
                     : std::format("{}X", 2 * graphics.smoothing);
        case SettingRow::GLOW:
          return OnOrOff(graphics.glow, texts);
        case SettingRow::SKY:
          return OnOrOff(detail.sky, texts);
        case SettingRow::SCENERY:
          return OnOrOff(detail.objects, texts);
        case SettingRow::SEARCHLIGHTS:
          return OnOrOff(detail.lights, texts);
        case SettingRow::DISPLAY:
          return options.fullscreen ? "FULLSCREEN" : "WINDOW";
        case SettingRow::SCREEN_SIZE:
          return SizeText(options, texts);
        case SettingRow::START_MAXIMIZED:
          return OnOrOff(options.startsMaximized, texts);
        case SettingRow::PICTURE:
          return options.widePicture ? "WIDE" : "4:3";
        case SettingRow::CAMERA:
          return std::string(CameraViewText(options.cameraView));
        case SettingRow::MAP:
          return OnOrOff(options.showsMap, texts);
        case SettingRow::SKIP_INTRO:
          return OnOrOff(options.skipsIntro, texts);
        case SettingRow::MUSIC:
          return OnOrOff(options.music, texts);
        case SettingRow::SOUND_EFFECTS:
          return OnOrOff(options.soundEffects, texts);
        case SettingRow::VIBRATION:
          return OnOrOff(options.vibration, texts);
      }
    }

    // In the place of the rows, in our words: the original asks only whether
    // to keep a replay, and its answers say so.
    void AddDeleteQuestion(Overlay& overlay, const MenuScreen& menu) {
      constexpr float SIZE = 12.0f;
      constexpr float TO_TEXT = 50.0f;
      constexpr float TO_ANSWERS = 190.0f;
      constexpr float TITLE = TitleOnBoard(TO_ANSWERS);
      overlay.lines.push_back(
          Centered(std::format("{}?", DELETE_SAVE), TITLE, 14.0f));
      float y = TITLE + TO_TEXT;
      for (const char* const line : {
               "Your open stages and machines,",
               "ranks, best times and own replays",
               "will be gone for good, the remix's too.",
               "The settings stay.",
           }) {
        overlay.lines.push_back(Centered(line, y, SIZE));
        y += 26.0f;
      }
      const bool isYes =
          menu.CurrentDeletion() == MenuScreen::Deletion::ASKED_YES;
      const bool isMarked = IsMarkedAt(game::ScreenTimeAt(menu.PageTicks()));
      const auto add = [&](std::string_view answer, bool isChosen, float x) {
        TextLine line =
            Centered(isChosen && isMarked ? std::format("<<{}>>", answer)
                                          : std::string(answer),
                     TITLE + TO_ANSWERS, 14.0f);
        line.x = x;
        overlay.lines.push_back(line);
      };
      add("YES", isYes, 240.0f);
      add("NO", !isYes, 400.0f);
    }

    void AddSettingsPage(Overlay& overlay, const MenuScreen& menu,
                         const game::Options& options, const GameText& texts) {
      // The board has come down by then.
      constexpr double FROM = 50.0;
      constexpr float SIZE = 12.0f;
      constexpr float TO_ROWS = 36.0f;
      // Eleven rows fit on the board. A short page has them farther apart.
      constexpr float CLOSEST = 22.5f;
      constexpr float FARTHEST = 30.0f;
      constexpr float ALL = 210.0f;
      if (game::ScreenTimeAt(menu.PageTicks()) <= FROM) {
        return;
      }
      using SettingRow = MenuScreen::SettingRow;
      if (menu.IsAskingToDelete()) {
        AddDeleteQuestion(overlay, menu);
        return;
      }
      const std::vector<SettingRow> rows = menu.Rows(options);
      const auto steps = static_cast<float>(rows.size() - 1);
      const float step = std::clamp(ALL / steps, CLOSEST, FARTHEST);
      const float title = TitleOnBoard(TO_ROWS + steps * step);
      overlay.lines.push_back(
          Centered(std::string(TitleOf(menu.CurrentSettings())), title, 14.0f));
      float y = title + TO_ROWS;
      for (const SettingRow row : rows) {
        if (row == menu.ChosenRow()) {
          overlay.lines.push_back({
              .text = texts.Get(Text::OPTION_CURSOR),
              .x = 120.0f,
              .y = y,
              .size = SIZE,
          });
        }
        const std::string value = ValueOf(row, menu, options, texts);
        overlay.lines.push_back({
            .text = LabelOf(row, texts),
            .x = 150.0f,
            .y = y,
            .size = SIZE,
        });
        if (!value.empty()) {
          overlay.lines.push_back({
              .text = value,
              .x = 500.0f,
              .y = y,
              .size = SIZE,
              .align = Align::RIGHT,
          });
        }
        y += step;
      }
    }

  }  // namespace

  bool IsMarkedAt(double time) {
    return static_cast<int>(time) % 20 < 10;
  }

  SheetPart At(Sheet sheet, const render::Rectangle& from, float x, float y) {
    return {
        .sheet = sheet,
        .from = from,
        .to =
            {
                .left = x,
                .top = y,
                .right = x + from.right - from.left,
                .bottom = y + from.bottom - from.top,
            },
    };
  }

  TextLine LineFor(const PicturedWord& word) {
    // The original's letters are so much wider than the font's.
    constexpr float STRETCH = 1.25f;
    const float cell = word.height / render::TEKTUR_CAPITAL;
    return {
        .text = word.text,
        .x = word.x,
        .y = word.line - cell * render::TEKTUR_LINE,
        .size = cell / 2.0f,
        .color = word.color,
        .align = word.align,
        .isSlanted = false,
        .stretch = STRETCH,
    };
  }

  std::string StageText(const GameText& texts, Text key, int stage,
                        std::optional<int> course) {
    constexpr std::string_view ORIGINALS = "Stage";
    constexpr std::string_view REMIX = "Remix";
    const int number = game::StageInItsGame(stage) + 1;
    std::string text = course ? texts.Get(key, std::array{number, *course + 1})
                              : texts.Get(key, std::array{number});
    const std::size_t word = text.find(ORIGINALS);
    if (game::IsRemix(stage) && word != std::string::npos) {
      text.replace(word, ORIGINALS.size(), REMIX);
    }
    return text;
  }

  Overlay MenuOverlay(const MenuScreen& menu, const game::CourseSet& replays,
                      const game::SaveData& save, const GameText& texts,
                      float part) {
    using Page = MenuScreen::Page;
    const game::RaceSetup setup = menu.Setup();
    const bool isStuck = !menu.CanGoOn(replays, save);
    Overlay overlay;
    switch (menu.CurrentPage()) {
      case Page::TITLE: {
        constexpr float NAME_FROM = 30.0f;
        const float time =
            game::TicksAt(menu.PageTicks(), part) * game::SCREEN_TIME_PER_TICK;
        if (time > NAME_FROM) {
          overlay.pictures.push_back(TitleName((time - NAME_FROM) * 0.01f));
        }
        overlay.lines.push_back(Help(texts.Get(Text::MENU_START)));
        break;
      }
      case Page::MODES:
        overlay.lines.push_back(PageTitle("Mode Select"));
        overlay.lines.push_back(Help(texts.Get(Text::MENU_MODE_HELP)));
        overlay.lines.push_back(ChosenName(ModeText(menu.Chosen(), texts)));
        break;
      case Page::MACHINES:
        AddMachinePage(overlay, setup.machine, texts);
        if (isStuck) {
          // Never a machine that is open from the start.
          const int stage = game::StageOpening(setup.machine).value_or(0);
          overlay.lines.push_back(
              Hindrance(StageText(texts, Text::MENU_STAGE_NEEDED, stage)));
        }
        break;
      case Page::STAGES: {
        const int stage = setup.course.stage;
        overlay.lines.push_back(PageTitle("Stage Select"));
        overlay.lines.push_back(Help(texts.Get(Text::MENU_STAGE_HELP)));
        overlay.lines.push_back(
            ChosenName(StageText(texts, Text::MENU_STAGE_NUMBER, stage)));
        if (isStuck) {
          // The one before it.
          overlay.lines.push_back(
              Hindrance(StageText(texts, Text::MENU_STAGE_NEEDED, stage - 1)));
        }
        if (setup.mode == game::RaceMode::RACING) {
          constexpr Color GREEN{.red = 0.5f, .green = 1.0f};
          const game::Rank rank =
              save.bestRanks.at(static_cast<std::size_t>(stage));
          overlay.lines.push_back(
              Centered(texts.Get(RankText(rank)), 260.0f, 15.0f, GREEN));
        }
        break;
      }
      case Page::COURSES:
        overlay.lines.push_back(PageTitle("Stage Select"));
        overlay.lines.push_back(Help(texts.Get(Text::MENU_STAGE_HELP)));
        overlay.lines.push_back(ChosenName(StageText(
            texts, Text::RACE_STAGE, setup.course.stage, setup.course.course)));
        if (isStuck) {
          overlay.lines.push_back(Hindrance(texts.Get(Text::MENU_NO_REPLAY)));
        }
        break;
      case Page::SETTINGS:
        AddSettingsPage(overlay, menu, save.options, texts);
        break;
      case Page::INTRO:
      case Page::TO_RACE:
      case Page::TO_ATTRACT:
      case Page::TO_EXIT:
        break;
    }
    return overlay;
  }

  Overlay DemoOverlay(const game::CourseDemoScreen& demo,
                      const game::CourseNumber& number, const GameText& texts,
                      float part, const PictureFrame& frame) {
    using Demo = game::CourseDemoScreen;
    // Where a credit stands, and the texts of its two lines.
    struct Place {
      Text role = Text::CREDITS_DIRECTOR;
      Text name = Text::CREDITS_DIRECTOR_NAME;
      float x = 0.0f;
      float y = 0.0f;
      Align align = Align::LEFT;
    };
    constexpr std::array<Place, 4> PLACES{
        Place{.x = 40.0f, .y = 230.0f},
        Place{
            .role = Text::CREDITS_GRAPHICS,
            .name = Text::CREDITS_GRAPHICS_NAME,
            .x = 130.0f,
            .y = 350.0f,
        },
        Place{
            .role = Text::CREDITS_SOUND,
            .name = Text::CREDITS_SOUND_NAME,
            .x = 600.0f,
            .y = 160.0f,
            .align = Align::RIGHT,
        },
        Place{
            .role = Text::CREDITS_MUSIC,
            .name = Text::CREDITS_MUSIC_NAME,
            .x = 540.0f,
            .y = 300.0f,
            .align = Align::RIGHT,
        },
    };
    constexpr float SIZE = 20.0f;
    Overlay overlay;
    if (const auto name = demo.NameShown(part)) {
      overlay.pictures.push_back(DemoName(*name));
    }
    if (const auto credit = demo.CreditShown()) {
      const Place& place = PLACES.at(static_cast<std::size_t>(*credit));
      // The original gives them a shadow. Ours have an edge, like all words.
      for (const bool isName : {false, true}) {
        overlay.lines.push_back({
            .text = texts.Get(isName ? place.name : place.role),
            .x = place.x,
            .y = place.y + (isName ? 30.0f : 0.0f),
            .size = SIZE,
            .align = place.align,
        });
      }
    }
    if (demo.ShownPart() == Demo::Part::DRIVE) {
      overlay.lines.push_back({
          .text = texts.Get(Text::GAME_NAME),
          .x = 20.0f + frame.room.Left(10.0f, 50.0f),
          .y = 10.0f,
          .size = SIZE,
          .color = {.red = 1.0f, .green = 0.3f, .blue = 0.3f},
      });
      overlay.lines.push_back({
          .text =
              StageText(texts, Text::RACE_STAGE, number.stage, number.course),
          .x = frame.room.Right(425.0f, 465.0f) - 30.0f,
          .y = 425.0f,
          .size = SIZE,
          .color = {.red = 0.3f, .green = 0.3f, .blue = 1.0f},
          .align = Align::RIGHT,
      });
    }
    return overlay;
  }

  Overlay ClosingOverlay(const game::ClosingScreen& closing,
                         const GameText& texts) {
    using Card = game::ClosingScreen::Card;
    Overlay overlay;
    const auto shown = closing.CardShown();
    if (!shown) {
      return overlay;
    }
    const auto add = [&](Text text, float y, float size,
                         const Color& color = WHITE) {
      overlay.lines.push_back(
          Centered(texts.Get(text), y, size,
                   {
                       .red = color.red * shown->brightness,
                       .green = color.green * shown->brightness,
                       .blue = color.blue * shown->brightness,
                   }));
    };
    const auto credit = [&](Text role, Text name) {
      add(role, 200.0f, 22.0f);
      add(name, 240.0f, 26.0f);
    };
    switch (shown->card) {
      case Card::MAKER:
        add(Text::CREDITS_TITLE_START, 185.0f, 22.0f);
        add(Text::CREDITS_DIRECTOR_NAME, 220.0f, 22.0f);
        add(Text::CREDITS_TITLE_END, 255.0f, 22.0f);
        break;
      case Card::GAME:
        add(Text::GAME_NAME, 220.0f, 34.0f, {.red = 1.0f, .green = 0.5f});
        break;
      case Card::DIRECTOR:
        credit(Text::CREDITS_DIRECTOR, Text::CREDITS_DIRECTOR_NAME);
        break;
      case Card::GRAPHICS:
        credit(Text::CREDITS_GRAPHICS, Text::CREDITS_GRAPHICS_NAME);
        break;
      case Card::SOUND:
        credit(Text::CREDITS_SOUND, Text::CREDITS_SOUND_NAME);
        break;
      case Card::MUSIC:
        credit(Text::CREDITS_MUSIC, Text::CREDITS_MUSIC_NAME);
        break;
      case Card::RANK: {
        constexpr Color PALE{.red = 0.7f, .green = 0.7f, .blue = 1.0f};
        add(Text::CREDITS_YOUR_RANK, 200.0f, 22.0f, PALE);
        add(RankText(closing.StageRank()), 240.0f, 32.0f, PALE);
        break;
      }
      case Card::PRODUCTION:
        add(Text::CREDITS_PRODUCTION, 220.0f, 26.0f,
            {.red = 1.0f, .green = 1.0f});
        break;
    }
    return overlay;
  }

}  // namespace ace::app
