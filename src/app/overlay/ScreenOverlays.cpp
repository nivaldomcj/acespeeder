#include "app/display/WindowSize.hpp"
#include "app/overlay/GlowingWords.hpp"
#include "app/overlay/Overlay.hpp"
#include "game/base/Ticks.hpp"
#include "render/text/TekturFont.hpp"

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
    // Our last row there, and the question it leads to.
    constexpr std::string_view DELETE_SAVE = "Delete Saved Game";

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
      // as the page shows it. Original: 0x44c030, 0x44c050 and 0x44c070.
      constexpr std::array<std::array<float, 8>, 3> VALUES{
          {
              {0.8f, 0.4f, 0.6f, 1.0f, 0.3f, 0.7f, 0.5f, 0.9f},
              {0.7f, 0.9f, 0.6f, 0.3f, 1.0f, 0.8f, 0.5f, 0.4f},
              {0.7f, 0.4f, 0.8f, 0.6f, 0.9f, 0.3f, 0.5f, 1.0f},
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
        const float value = VALUES.at(static_cast<std::size_t>(bar))
                                .at(static_cast<std::size_t>(machine));
        overlay.pictures.push_back(MachineBar(bar, value));
        overlay.lines.push_back({
            .text = texts.Get(Following(Text::MACHINE_SPEED, bar)),
            .x = 330.0f,
            .y = 300.0f + static_cast<float>(bar) * 20.0f,
            .size = 9.0f,
            .color = GREY,
        });
      }
    }

    Text SoundText(const game::Options& options) {
      if (options.music) {
        return options.soundEffects ? Text::OPTION_SOUND_ALL
                                    : Text::OPTION_SOUND_MUSIC;
      }
      return options.soundEffects ? Text::OPTION_SOUND_EFFECTS
                                  : Text::OPTION_OFF;
    }

    // The original's words, and the glow's after them.
    std::string GraphicsText(const game::Options& options,
                             const GameText& texts) {
      constexpr std::array TEXTS{
          Text::OPTION_GRAPHICS_ALL,       Text::OPTION_GRAPHICS_SKY_OBJECTS,
          Text::OPTION_GRAPHICS_SKY_LIGHT, Text::OPTION_GRAPHICS_OBJECTS_LIGHT,
          Text::OPTION_GRAPHICS_SKY,       Text::OPTION_GRAPHICS_OBJECTS,
          Text::OPTION_GRAPHICS_LIGHT,     Text::OPTION_OFF,
      };
      constexpr std::string_view GLOW = "GLOW";
      const Text text = TEXTS.at(static_cast<std::size_t>(options.graphics));
      if (!options.glow) {
        return texts.Get(text);
      }
      return text == Text::OPTION_OFF
                 ? std::string(GLOW)
                 : std::format("{}&{}", texts.Get(text), GLOW);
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

    struct RowTexts {
      std::string label;
      std::string value;
    };

    // The original's words for its rows, ours for the others.
    RowTexts TextsOf(MenuScreen::SettingRow row, const game::Options& options,
                     const GameText& texts) {
      using SettingRow = MenuScreen::SettingRow;
      switch (row) {
        case SettingRow::SOUND:
          return {
              .label = texts.Get(Text::OPTION_SOUND),
              .value = texts.Get(SoundText(options)),
          };
        case SettingRow::GRAPHICS:
          return {
              .label = texts.Get(Text::OPTION_GRAPHICS),
              .value = GraphicsText(options, texts),
          };
        case SettingRow::SCREEN_SIZE:
          return {
              .label = texts.Get(Text::OPTION_SCREEN),
              .value = SizeText(options, texts),
          };
        case SettingRow::DISPLAY:
          return {
              .label = "Display",
              .value = options.fullscreen ? "FULLSCREEN" : "WINDOW",
          };
        case SettingRow::START_MAXIMIZED:
          return {
              .label = "Start Maximized",
              .value = OnOrOff(options.startsMaximized, texts),
          };
        case SettingRow::PICTURE:
          return {
              .label = "Picture",
              .value = options.widePicture ? "WIDE" : "4:3",
          };
        case SettingRow::SMOOTHING:
          return {
              .label = "Smooth Edges",
              .value = options.smoothing == 0
                           ? texts.Get(Text::OPTION_OFF)
                           : std::format("{}X", 2 * options.smoothing),
          };
        case SettingRow::LOOK:
          return {
              .label = "Look",
              .value = options.newLook ? "NEW" : "ORIGINAL",
          };
        case SettingRow::MAP:
          return {
              .label = "Map",
              .value = OnOrOff(options.showsMap, texts),
          };
        case SettingRow::VIBRATION:
          return {
              .label = "Vibration",
              .value = OnOrOff(options.vibration, texts),
          };
        case SettingRow::DELETE_SAVE:
          // Its value is what came of it: DeletionText.
          return {.label = std::string(DELETE_SAVE), .value = ""};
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
      // Eleven rows fit on the board.
      constexpr float ROW = 22.5f;
      if (game::ScreenTimeAt(menu.PageTicks()) <= FROM) {
        return;
      }
      using SettingRow = MenuScreen::SettingRow;
      if (menu.IsAskingToDelete()) {
        AddDeleteQuestion(overlay, menu);
        return;
      }
      const std::vector<SettingRow> rows = menu.Rows(options);
      const float title =
          TitleOnBoard(TO_ROWS + static_cast<float>(rows.size() - 1) * ROW);
      overlay.lines.push_back(Centered(std::string(SETTINGS), title, 14.0f));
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
        const RowTexts shown = TextsOf(row, options, texts);
        const std::string value =
            row == SettingRow::DELETE_SAVE
                ? std::string(DeletionText(menu.CurrentDeletion()))
                : shown.value;
        overlay.lines.push_back({
            .text = shown.label,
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
        y += ROW;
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
