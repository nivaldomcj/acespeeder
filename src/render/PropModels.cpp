#include "render/PropModels.hpp"

#include "game/Course.hpp"
#include "game/RaceSetup.hpp"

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

  }  // namespace

  void AddProp(std::vector<SceneItem>& items, ModelCache& models,
               const Prop& prop, const std::optional<Fog>& fog) {
    const Shown shown = ShownAs(prop);
    const auto first = static_cast<std::ptrdiff_t>(items.size());
    models.Get(shown.file)
        .AddTo(items,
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

  void AddDoors(std::vector<SceneItem>& items, ModelCache& models,
                const game::Doors& doors, float part,
                const math::Pose& camera) {
    if (!doors.AreShown()) {
      return;
    }
    const std::array<math::Pose, 2> halves = doors.At(part, camera);
    const auto add = [&](const char* file, const math::Pose& half) {
      models.Get(file).AddTo(items,
                             {
                                 .position = half.position,
                                 .orientation = half.orientation,
                                 .scale = {.x = 60.0f, .y = 60.0f, .z = 100.0f},
                             });
    };
    add("doora.x", halves.front());
    add("doorb.x", halves.back());
  }

}  // namespace ace::render
