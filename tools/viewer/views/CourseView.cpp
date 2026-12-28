#include "viewer/views/CourseView.hpp"

#include "assets/files/Files.hpp"
#include "assets/formats/CourseFile.hpp"
#include "game/base/Ticks.hpp"
#include "game/course/Road.hpp"
#include "render/course/Effects.hpp"
#include "render/course/SkyMirror.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <span>
#include <utility>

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

    render::Box BoxAround(const game::Course& course) {
      render::Box box{
          .low = course.segments.front().start,
          .high = course.segments.front().start,
      };
      for (const game::CourseSegment& segment : course.segments) {
        const math::Vector3& at = segment.start;
        box.low = {
            .x = std::min(box.low.x, at.x),
            .y = std::min(box.low.y, at.y),
            .z = std::min(box.low.z, at.z),
        };
        box.high = {
            .x = std::max(box.high.x, at.x),
            .y = std::max(box.high.y, at.y),
            .z = std::max(box.high.z, at.z),
        };
      }
      return box;
    }

  }  // namespace

  bool CourseView::IsCourse(std::string_view name) {
    return name.size() == 3 && IsDigitUpTo(name.front(), game::ALL_STAGES) &&
           name.at(1) == '-' &&
           IsDigitUpTo(name.back(), game::CoursesIn(name.front() - '1'));
  }

  CourseView::CourseView(Models& models, const Options& options,
                         const ShownLook& look, std::string_view name)
      : models(&models), look(look), ticks(options.time) {
    if (options.machine != 0) {
      placed = {
          .number = options.machine,
          .placement = options.machinePlacement,
      };
    }
    Load({.stage = name.front() - '1', .course = name.back() - '1'},
         options.along);
    if (options.camera) {
      following = false;
      position = options.camera->position;
      orientation = options.camera->orientation;
    }
  }

  void CourseView::Load(const game::CourseNumber& next, float start) {
    const std::string name = assets::CourseFileName(next.stage, next.course);
    game::Course read =
        assets::ReadCourse(assets::ReadTextFile(models->Data() / name), name);
    drawn = Dress(read, look);
    number = next;
    course = std::move(read);
    around = BoxAround(course);
    along = std::fmod(start, static_cast<float>(DrawnSegments(course)));
    following = true;
    FollowRoad();
  }

  std::unique_ptr<render::DrawnCourse> CourseView::Dress(
      const game::Course& bare, const ShownLook& next) {
    return std::make_unique<render::DrawnCourse>(
        models->Gpu(), bare, models->With(next.textures),
        SomeSearchlights(bare), std::span<const render::TintedStretch>{},
        next.detail);
  }

  void CourseView::Show(const ShownLook& next) {
    // A machine isn't part of what is made once.
    if (next.textures != look.textures || next.detail != look.detail) {
      drawn = Dress(course, next);
    }
    look = next;
  }

  const ShownLook& CourseView::Look() const {
    return look;
  }

  std::string CourseView::Subject() const {
    return std::format("{}-{}", number.stage + 1, number.course + 1);
  }

  std::string CourseView::Title() const {
    return "Course " + Subject();
  }

  void CourseView::Step(int by) {
    // The remix's stages leave some places free, and may not be there.
    game::CourseNumber next = number;
    for (int place = 1; place <= game::COURSE_PLACES; ++place) {
      next = game::CourseNumber::At((next.Index() + by + game::COURSE_PLACES) %
                                    game::COURSE_PLACES);
      if (assets::Exists(models->Data() /
                         assets::CourseFileName(next.stage, next.course))) {
        break;
      }
    }
    Load(next, 0.0f);
    ticks = 0.0f;
    // It was meant for the course before.
    placed.reset();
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
      isDriving = true;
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

  void CourseView::Advance(float seconds, bool hasKeys) {
    // Units a second; a machine reaches about 2,000.
    constexpr float ROAD_SPEED = 3000.0f;
    if (isTimeRunning) {
      ticks += seconds * game::TICKS_PER_SECOND;
    }
    if (hasKeys) {
      Fly(seconds);
    }
    if (!following) {
      return;
    }
    if (isDriving) {
      along = AlongRoad(course, along, seconds * ROAD_SPEED);
    }
    FollowRoad();
  }

  int CourseView::Machine() const {
    return placed ? placed->number : look.machine;
  }

  void CourseView::AddMachineTo(render::Scene& scene) {
    // How high a machine floats that drives, and how far below it the
    // original's shadow lies.
    constexpr float HEIGHT = 20.0f;
    constexpr float SHADOW_BELOW = 2.0f;
    render::Placement placement;
    float skyOver = 1.0f;
    if (placed) {
      // The road is not looked for: the shadow lies where one would be.
      placement = placed->placement;
    } else {
      const game::RoadPlace place =
          game::PlaceOnRoad(along, game::ROAD_MIDDLE, HEIGHT);
      const math::Pose pose = PoseOnRoad(course, place);
      placement.position = pose.position;
      placement.orientation = pose.orientation;
      skyOver = render::SkyOver(course, place.segment, pose.position);
    }
    render::Placement shadow = placement;
    shadow.position = shadow.position - SHADOW_BELOW * shadow.orientation.up;
    render::ModelCache& cache = models->With(look.textures);
    const render::Placement lowered = drawn->Lowered(placement);
    drawn->AddShadow(scene, cache, Machine(), lowered, shadow, skyOver);
    AddMachine(scene.items, cache, Machine(), lowered, 0.0f, ticks,
               drawn->Haze(), skyOver);
  }

  render::Scene CourseView::MakeScene() {
    render::Scene scene = drawn->MakeScene(position, orientation, ticks);
    if (Machine() != 0) {
      AddMachineTo(scene);
    }
    drawn->AddSearchlights(scene, ticks);
    return scene;
  }

  std::vector<ControlGroup> CourseView::MakeControls() {
    return {
        LookControls(),
        RoadControls(),
        TimeGroup(ticks, isTimeRunning),
        CameraControls(),
    };
  }

  ControlGroup CourseView::LookControls() {
    const auto detailSwitch = [this](std::string name,
                                     bool game::Detail::* part) {
      return Switch{
          .name = std::move(name),
          .isOn = look.detail.*part,
          .set =
              [this, part](bool isOn) {
                ShownLook next = look;
                next.detail.*part = isOn;
                Show(next);
              },
      };
    };
    std::vector<std::string> machines{"None"};
    for (int each = 1; each <= game::MACHINES; ++each) {
      machines.push_back(std::format("machine{}.x", each));
    }
    return {
        .name = "Look",
        .controls =
            {
                TexturesChoice(*models, look,
                               [this](const ShownLook& next) { Show(next); }),
                detailSwitch("Sky light", &game::Detail::skyLight),
                detailSwitch("Reflections", &game::Detail::reflections),
                detailSwitch("Glow", &game::Detail::glow),
                Choice{
                    .name = "Shadows",
                    // As game::Shadows counts them and the game names them.
                    .options =
                        {
                            "Off",
                            "Legacy",
                            "Soft",
                            "Machines",
                            "Everything",
                        },
                    .picked = static_cast<std::size_t>(look.detail.shadows),
                    .set =
                        [this](std::size_t picked) {
                          ShownLook next = look;
                          next.detail.shadows =
                              static_cast<game::Shadows>(picked);
                          Show(next);
                        },
                },
                Choice{
                    .name = "Machine",
                    .options = std::move(machines),
                    .picked = static_cast<std::size_t>(Machine()),
                    .set =
                        [this](std::size_t picked) {
                          ShownLook next = look;
                          next.machine = static_cast<int>(picked);
                          Show(next);
                          placed.reset();
                        },
                },
            },
    };
  }

  ControlGroup CourseView::RoadControls() {
    const auto last = static_cast<float>(DrawnSegments(course));
    return {
        .name = "Road",
        .controls =
            {
                Switch{
                    .name = "Follow the road (F)",
                    .isOn = following,
                    .set = [this](bool isOn) { following = isOn; },
                },
                Switch{
                    .name = "Drive along it",
                    .isOn = following && isDriving,
                    .set =
                        [this](bool isOn) {
                          isDriving = isOn;
                          following = following || isOn;
                        },
                },
                Slider{
                    .name = "Segment",
                    .value = along,
                    .high = last,
                    .digits = 2,
                    .set =
                        [this, last](float value) {
                          // The end is the start again, but the slider stays
                          // where it was pulled.
                          along = std::clamp(value, 0.0f,
                                             std::nextafter(last, 0.0f));
                          isDriving = false;
                          following = true;
                          FollowRoad();
                        },
                },
            },
    };
  }

  ControlGroup CourseView::CameraControls() {
    return {
        .name = "Camera",
        .controls =
            {
                PositionSlider("X", &math::Vector3::x),
                PositionSlider("Y", &math::Vector3::y),
                PositionSlider("Z", &math::Vector3::z),
                AngleSlider("Heading", HALF_TURN, &CameraAngles::heading),
                AngleSlider("Tilt", STEEPEST_TILT, &CameraAngles::tilt),
                AngleSlider("Bank", HALF_TURN, &CameraAngles::bank),
            },
    };
  }

  Slider CourseView::PositionSlider(std::string name,
                                    float math::Vector3::* axis) {
    constexpr float BESIDE = 5000.0f;
    return {
        .name = std::move(name),
        .value = position.*axis,
        .low = around.low.*axis - BESIDE,
        .high = around.high.*axis + BESIDE,
        .set =
            [this, axis](float value) {
              position.*axis = value;
              following = false;
            },
    };
  }

  Slider CourseView::AngleSlider(std::string name, float most,
                                 float CameraAngles::* angle) {
    return {
        .name = std::move(name),
        .value = AnglesOf(orientation).*angle,
        .low = -most,
        .high = most,
        .digits = 1,
        .set =
            [this, angle](float value) {
              CameraAngles angles = AnglesOf(orientation);
              angles.*angle = value;
              orientation = OrientationOf(angles);
              following = false;
            },
    };
  }

  std::vector<UsedTexture> CourseView::ReadTextures() {
    const int set = course.scenerySet + 1;
    std::vector<std::string> names{
        std::format("course{}.bmp", set),
        std::format("sky{}.bmp", set),
    };
    render::ModelCache& cache = models->With(look.textures);
    const std::string above = std::format("skytop{}.bmp", set);
    if (cache.Textures().ReadAdded(above)) {
      names.push_back(above);
    }
    std::vector<std::string> files{std::format("ground{}.x", set)};
    for (const game::Gate& gate : course.gates) {
      files.push_back(std::format("gate{}.x", gate.model + 1));
    }
    for (const game::Building& building : course.buildings) {
      files.push_back(std::format("build{}.x", building.model + 1));
    }
    files.insert(files.end(), {"title.x", "titbar.x"});
    std::ranges::sort(files);
    files.erase(std::ranges::unique(files).begin(), files.end());
    for (const std::string& file : files) {
      std::ranges::move(TexturesOf(cache.Read(file), render::LookOfModel(file)),
                        std::back_inserter(names));
    }
    names.insert(names.end(), {"jboard.bmp", "search.bmp"});
    return models->Used(look.textures, names);
  }

}  // namespace ace::viewer
