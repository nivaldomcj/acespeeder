#include "viewer/views/CourseView.hpp"

#include "assets/files/Files.hpp"
#include "assets/formats/CourseFile.hpp"
#include "game/base/Ticks.hpp"
#include "game/course/Road.hpp"
#include "render/course/Effects.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <span>

namespace ace::viewer {

  namespace {

    bool IsDigitUpTo(char c, int most) {
      return c >= '1' && c < '1' + most;
    }

    // The last segment only closes the loop.
    std::size_t DrawnSegments(const game::Course& course) {
      return course.segments.size() - 1;
    }

    // Always the same pick: spread evenly, but without a pattern to see.
    std::vector<render::Searchlight> SomeSearchlights(
        const game::Course& course) {
      constexpr float GOLDEN = 0.61803399f;
      const auto part = [](float number) {
        return number - std::floor(number);
      };
      const auto drawnSegments = static_cast<float>(DrawnSegments(course));
      std::vector<render::Searchlight> lights;
      for (std::size_t i = 2; i < course.segments.size(); ++i) {
        const auto number = static_cast<float>(i);
        const float distance = 1500.0f + 3500.0f * part(5.0f * GOLDEN * number);
        lights.push_back({
            .position = part(GOLDEN * number) * drawnSegments,
            .sideways = i % 2 == 0 ? distance : -distance,
            .turn = 6.28f * part(3.0f * GOLDEN * number),
            .phase = 1000.0f * part(7.0f * GOLDEN * number),
        });
      }
      return lights;
    }

  }  // namespace

  bool CourseView::IsCourse(std::string_view name) {
    return name.size() == 3 && IsDigitUpTo(name.front(), game::ALL_STAGES) &&
           name.at(1) == '-' &&
           IsDigitUpTo(name.back(), game::CoursesIn(name.front() - '1'));
  }

  CourseView::CourseView(const render::Gpu& gpu, const Options& options,
                         std::string_view name)
      : gpu(&gpu),
        data(options.data),
        models(gpu, options.data),
        number{.stage = name.front() - '1', .course = name.back() - '1'},
        ticks(options.time),
        machine(options.machine),
        machinePlacement(options.machinePlacement) {
    Load(options.along);
    if (options.camera) {
      following = false;
      position = options.camera->position;
      orientation = options.camera->orientation;
    }
  }

  void CourseView::Load(float start) {
    const std::string name =
        assets::CourseFileName(number.stage, number.course);
    course = assets::ReadCourse(assets::ReadTextFile(data / name), name);
    // With the original's look, to compare it with that.
    drawn = std::make_unique<render::DrawnCourse>(
        *gpu, course, models, SomeSearchlights(course),
        std::span<const render::TintedStretch>{},
        game::Detail{
            .skyLight = false,
            .reflections = false,
            .shadows = game::Shadows::LEGACY,
        });
    along = std::fmod(start, static_cast<float>(DrawnSegments(course)));
    following = true;
    FollowRoad();
  }

  std::string CourseView::Title() const {
    return std::format("Course {}-{}", number.stage + 1, number.course + 1);
  }

  void CourseView::Step(int by) {
    // The remix's stages leave some places free, and may not be there.
    for (int place = 1; place <= game::COURSE_PLACES; ++place) {
      number = game::CourseNumber::At(
          (number.Index() + by + game::COURSE_PLACES) % game::COURSE_PLACES);
      if (assets::Exists(data /
                         assets::CourseFileName(number.stage, number.course))) {
        break;
      }
    }
    ticks = 0.0f;
    machine = 0;
    Load(0.0f);
  }

  void CourseView::HandleEvent(const SDL_Event& event) {
    constexpr float RADIANS_PER_PIXEL = 0.005f;
    if (event.type == SDL_EVENT_MOUSE_MOTION &&
        (event.motion.state & SDL_BUTTON_LMASK) != 0) {
      following = false;
      // Around its own side, and around the world's height.
      orientation = math::AroundX(event.motion.yrel * RADIANS_PER_PIXEL) *
                    orientation *
                    math::AroundY(event.motion.xrel * RADIANS_PER_PIXEL);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F) {
      following = !following;
    }
  }

  void CourseView::FollowRoad() {
    constexpr float BEHIND = 90.0f;
    constexpr float ABOVE = 60.0f;
    const game::RoadPlace place =
        game::PlaceOnRoad(along, game::ROAD_MIDDLE, ABOVE);
    const math::Orientation road = RoadOrientation(course, place);
    position = PositionInWorld(course, place) - BEHIND * road.forward;
    orientation = math::AroundX(0.2f) * road;
  }

  void CourseView::Fly(float seconds) {
    constexpr float SPEED = 1500.0f;
    constexpr float FAST = 5.0f;
    int keyCount = 0;
    const bool* const state = SDL_GetKeyboardState(&keyCount);
    const std::span<const bool> keys(state, static_cast<std::size_t>(keyCount));
    const auto push = [&](SDL_Scancode ahead, SDL_Scancode back) {
      const auto held = [&](SDL_Scancode key) {
        return *std::next(keys.begin(), key) ? 1.0f : 0.0f;
      };
      return held(ahead) - held(back);
    };
    const math::Vector3 direction{
        .x = push(SDL_SCANCODE_D, SDL_SCANCODE_A),
        .y = push(SDL_SCANCODE_E, SDL_SCANCODE_Q),
        .z = push(SDL_SCANCODE_W, SDL_SCANCODE_S),
    };
    if (direction == math::Vector3{}) {
      return;
    }
    following = false;
    const bool fast = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
    position = position + seconds * SPEED * (fast ? FAST : 1.0f) *
                              ToWorld(direction, orientation);
  }

  void CourseView::Advance(float seconds) {
    // Units a second; a machine reaches about 2,000.
    constexpr float ROAD_SPEED = 3000.0f;
    ticks += seconds * game::TICKS_PER_SECOND;
    Fly(seconds);
    if (!following) {
      return;
    }
    along = AlongRoad(course, along, seconds * ROAD_SPEED);
    FollowRoad();
  }

  render::Scene CourseView::MakeScene() {
    render::Scene scene = drawn->MakeScene(position, orientation, ticks);
    if (machine != 0) {
      // The road is not looked for: the shadow lies where one would be.
      constexpr float SHADOW_BELOW = 2.0f;
      render::Placement shadow = machinePlacement;
      shadow.position = shadow.position - SHADOW_BELOW * shadow.orientation.up;
      drawn->AddShadow(scene, models, machine, machinePlacement, shadow, 1.0f);
      AddMachine(scene.items, models, machine, machinePlacement, 0.0f, ticks,
                 drawn->Haze());
    }
    drawn->AddSearchlights(scene, ticks);
    return scene;
  }

}  // namespace ace::viewer
