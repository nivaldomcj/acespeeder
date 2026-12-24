#include "render/models/PropModels.hpp"

#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>

namespace ace::render {

  namespace {

    using game::Prop;
    using game::PropKind;

    // A model as a screen shows it.
    struct Shown {
      std::string file;
      math::Vector3 scale;
      // Multiplies the mesh's own colors.
      std::optional<Color> tint;
      std::optional<Gloss> gloss;
    };

    constexpr math::Vector3 Evenly(float scale) {
      return {.x = scale, .y = scale, .z = scale};
    }

    // The menu shows the machines a little brighter than a race does.
    constexpr Gloss MENU_GLOSS{
        .power = 2.0f,
        .specular = {.red = 1.2f, .green = 1.2f, .blue = 1.2f},
        .emissive = {.red = 0.5f, .green = 0.5f, .blue = 0.5f},
    };

    // The boxes of the modes go around the color circle. Original: 0x425b00.
    Color BoxColor(int number) {
      constexpr float BOXES = 5.0f;
      constexpr float THIRD = 1.0f / 3.0f;
      constexpr float DARKEST = 0.3f;
      const float hue = static_cast<float>(number) / BOXES;
      // How much there is of the color that is strongest at middle.
      const auto amount = [hue](float middle) {
        const float away = std::abs(hue - middle);
        const float near = std::min(away, 1.0f - away);
        return DARKEST + (1.0f - DARKEST) * std::max(1.0f - near / THIRD, 0.0f);
      };
      return {
          .red = amount(0.0f),
          .green = amount(THIRD),
          .blue = amount(2.0f * THIRD),
      };
    }

    // The stages' boards go from red to green, the courses' to blue. The
    // remix's stages, which are ours, go from blue to a lighter one.
    Color BoardColor(PropKind kind, int number) {
      constexpr float STEP = 0.1f;
      constexpr float LOW = 0.3f;
      constexpr float FROM = 0.4f;
      const bool isStage = kind == PropKind::STAGE_BOARD;
      const float along =
          STEP *
          static_cast<float>(isStage ? game::StageInItsGame(number) : number);
      const float rising = FROM + along;
      if (isStage && game::IsRemix(number)) {
        return {.red = LOW, .green = rising, .blue = 1.0f};
      }
      return {
          .red = 1.0f - along,
          .green = isStage ? rising : LOW,
          .blue = isStage ? LOW : rising,
      };
    }

    Shown ShownAs(const Prop& prop) {
      switch (prop.kind) {
        case PropKind::TITLE:
          return {.file = "title.x", .scale = Evenly(40.0f)};
        case PropKind::BACKGROUND:
          return {
              .file = "menuback.x",
              .scale = {.x = 300.0f, .y = 1200.0f, .z = 300.0f},
          };
        case PropKind::DISC:
          return {.file = "stage.x", .scale = Evenly(120.0f)};
        case PropKind::SETTINGS_BOARD:
          return {.file = "board.x", .scale = Evenly(60.0f)};
        case PropKind::MODE_BOX:
          return {
              .file = "box.x",
              .scale = Evenly(10.5f),
              .tint = BoxColor(prop.number),
          };
        case PropKind::MACHINE:
          return {
              .file = std::format("machine{}.x", prop.number + 1),
              .scale = Evenly(16.0f),
              .gloss = MENU_GLOSS,
          };
        case PropKind::STAGE_BOARD:
          return {
              .file = std::format("board{}.x",
                                  game::StageInItsGame(prop.number) + 1),
              .scale = Evenly(18.0f),
              .tint = BoardColor(prop.kind, prop.number),
          };
        case PropKind::COURSE_BOARD:
          return {
              .file = std::format("board{}.x", prop.number + 1),
              .scale = Evenly(18.0f),
              .tint = BoardColor(prop.kind, prop.number),
          };
        case PropKind::LETTER_T:
          return {.file = "tt.x", .scale = Evenly(100.0f)};
        case PropKind::LETTER_N:
          return {.file = "nn.x", .scale = Evenly(100.0f)};
        case PropKind::OPENING_GROUND:
          return {.file = "gro.x", .scale = Evenly(10'000.0f)};
        case PropKind::PRODUCTION:
          return {
              .file = "pro.x",
              .scale = {.x = 300.0f, .y = 180.0f, .z = 180.0f},
          };
        case PropKind::START_SIGN:
          return {.file = "title.x", .scale = Evenly(100.0f)};
        case PropKind::TUNNEL:
          return {
              .file = "tunnel.x",
              .scale = {.x = 1500.0f, .y = 1500.0f, .z = 48'000.0f},
          };
        case PropKind::ROLL:
          return {.file = "endroll.x", .scale = Evenly(1600.0f)};
      }
    }

    // What isn't open: dark, with just enough light on it to show its shape.
    // The machines' own pictures are darker than the boards.
    constexpr Color CLOSED_BOARD{.red = 0.3f, .green = 0.3f, .blue = 0.3f};
    constexpr Color CLOSED_MACHINE{.red = 0.45f, .green = 0.45f, .blue = 0.45f};
    constexpr Gloss CLOSED_GLOSS{
        .power = 2.0f,
        .specular = {.red = 0.25f, .green = 0.25f, .blue = 0.25f},
        .emissive = {.red = 0.1f, .green = 0.1f, .blue = 0.1f},
    };

    void Add(std::vector<SceneItem>& items, const DrawnModel& model,
             const Prop& prop, const Shown& shown,
             const std::optional<Fog>& fog = std::nullopt) {
      const auto first = static_cast<std::ptrdiff_t>(items.size());
      model.AddTo(items,
                  {
                      .position = prop.pose.position,
                      .orientation = prop.pose.orientation,
                      .scale = shown.scale,
                  },
                  fog);
      std::for_each(items.begin() + first, items.end(), [&](SceneItem& item) {
        item.look.tint = shown.tint.value_or(item.look.tint);
        item.look.gloss = shown.gloss.value_or(item.look.gloss);
      });
    }

  }  // namespace

  void AddProp(std::vector<SceneItem>& items, ModelCache& models,
               const Prop& prop, const std::optional<Fog>& fog) {
    const Shown shown = ShownAs(prop);
    Add(items, models.Get(shown.file), prop, shown, fog);
  }

  void AddClosedProp(std::vector<SceneItem>& items, ModelCache& models,
                     const Prop& prop) {
    Shown shown = ShownAs(prop);
    shown.tint = prop.kind == PropKind::MACHINE ? CLOSED_MACHINE : CLOSED_BOARD;
    shown.gloss = CLOSED_GLOSS;
    Add(items, models.Get(shown.file, Palette::GREYS), prop, shown);
  }

  void AddDoors(std::vector<SceneItem>& items, ModelCache& models,
                const game::Doors& doors, float part, const math::Pose& camera,
                float aspect) {
    if (!doors.AreShown()) {
      return;
    }
    // Half as wide as a door, whose model goes from -1 to 1.
    constexpr float WIDE = 60.0f;
    const std::array<math::Pose, 2> halves = doors.At(part, camera);
    const math::Vector3 beside = (2.0f * WIDE) * camera.orientation.right;
    const auto add = [&](float side) {
      const auto addHalf = [&](const char* file, const math::Pose& half) {
        models.Get(file).AddTo(
            items, {
                       .position = half.position + side * beside,
                       .orientation = half.orientation,
                       .scale = {.x = WIDE, .y = 60.0f, .z = 100.0f},
                   });
      };
      addHalf("doora.x", halves.front());
      addHalf("doorb.x", halves.back());
    };
    add(0.0f);
    if (aspect <= SCREEN_ASPECT) {
      return;
    }
    // As many as it takes to cover the deepest parts of the outermost, this
    // far from the camera.
    constexpr float DEEPEST = 63.0f;
    const float reach = DEEPEST * Camera{}.halfHeight * aspect;
    const auto count =
        static_cast<int>(std::ceil((reach - WIDE) / (2.0f * WIDE)));
    for (int side = 1; side <= count; ++side) {
      add(static_cast<float>(-side));
      add(static_cast<float>(side));
    }
  }

}  // namespace ace::render
