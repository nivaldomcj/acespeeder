#include "MadeBitmap.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/formats/CourseFile.hpp"
#include "game/MadeCourse.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "viewer/views/CourseView.hpp"
#include "viewer/views/FoundControl.hpp"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

using ace::math::Vector3;
using ace::render::Scene;
using ace::tests::FoundControl;
using ace::viewer::Choice;
using ace::viewer::CourseView;
using ace::viewer::Models;
using ace::viewer::Options;
using ace::viewer::Slider;
using ace::viewer::Switch;
using ace::viewer::UsedTexture;
using Catch::Matchers::WithinAbs;

namespace {

  std::vector<std::string> ModelNames() {
    std::vector<std::string> names{
        "sky1.x",   "ground1.x", "title.x",    "titbar.x",
        "build1.x", "search.x",  "backfire.x",
    };
    for (int machine = 1; machine <= 8; ++machine) {
      names.push_back(std::format("machine{}.x", machine));
      names.push_back(std::format("shadow{}.x", machine));
    }
    return names;
  }

  // Our ring as two courses, with a sky and a ground to take light from.
  class MadeCourses {
  public:
    MadeCourses() {
      std::filesystem::create_directories(data.Path() / "courses");
      for (const int course : {0, 1}) {
        ace::assets::WriteFile(
            data.Path() / ace::assets::CourseFileName(0, course),
            ace::assets::WriteCourse(ace::tests::RingCourse()));
      }
    }

    [[nodiscard]] const std::filesystem::path& Path() const {
      return data.Path();
    }

  private:
    ace::tests::MadeData data{ModelNames(),
                              {"sky1.bmp", "ground1.bmp", "course1.bmp"}};
  };

  void Press(CourseView& view, SDL_Keycode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    view.HandleEvent(event);
  }

  constexpr float SECOND = 1.0f;

}  // namespace

TEST_CASE("the viewer knows a course's name from a model's") {
  CHECK(CourseView::IsCourse("1-1"));
  CHECK(CourseView::IsCourse("9-4"));
  CHECK_FALSE(CourseView::IsCourse("9-5"));
  CHECK_FALSE(CourseView::IsCourse("0-1"));
  CHECK_FALSE(CourseView::IsCourse("ring.x"));
}

TEST_CASE("sliders put a course where the command line can") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView told(models, {.along = 2.5f, .time = 12.0f}, {}, "1-1");
  CourseView pulled(models, {}, {}, "1-1");
  FoundControl<Slider>(pulled, "Segment").set(2.5f);
  FoundControl<Slider>(pulled, "Ticks").set(12.0f);
  // Neither goes on by itself then.
  pulled.Advance(SECOND, false);
  CHECK(FoundControl<Slider>(pulled, "Segment").value == 2.5f);
  CHECK(FoundControl<Slider>(pulled, "Ticks").value == 12.0f);
  ace::render::PictureRenderer renderer(gpu.Get());
  constexpr std::uint32_t WIDTH = 160;
  constexpr std::uint32_t HEIGHT = 100;
  CHECK(renderer.Draw(pulled.MakeScene(), WIDTH, HEIGHT) ==
        renderer.Draw(told.MakeScene(), WIDTH, HEIGHT));
  // And goes on when it is told to.
  FoundControl<Switch>(pulled, "Drive along it").set(true);
  FoundControl<Switch>(pulled, "Time runs").set(true);
  pulled.Advance(0.1f * SECOND, false);
  CHECK(FoundControl<Slider>(pulled, "Segment").value > 2.5f);
  CHECK(FoundControl<Slider>(pulled, "Ticks").value > 12.0f);
}

TEST_CASE("the last segment's end can be pulled to") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {}, {}, "1-1");
  const auto segment = FoundControl<Slider>(view, "Segment");
  segment.set(segment.high);
  CHECK_THAT(FoundControl<Slider>(view, "Segment").value,
             WithinAbs(segment.high, 0.001));
  // What is typed in can be past it.
  segment.set(segment.high + 5.0f);
  CHECK_THAT(FoundControl<Slider>(view, "Segment").value,
             WithinAbs(segment.high, 0.001));
}

TEST_CASE("the camera's sliders take it off the road, and F puts it back") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {}, {}, "1-1");
  const Vector3 before = view.MakeScene().camera.position;
  FoundControl<Slider>(view, "Y").set(777.0f);
  FoundControl<Slider>(view, "Heading").set(45.0f);
  view.Advance(SECOND, false);
  const ace::render::Camera camera = view.MakeScene().camera;
  CHECK(camera.position == Vector3{.x = before.x, .y = 777.0f, .z = before.z});
  CHECK_THAT(FoundControl<Slider>(view, "Heading").value,
             WithinAbs(45.0, 0.01));
  CHECK_FALSE(FoundControl<Switch>(view, "Follow the road (F)").isOn);
  CHECK_FALSE(FoundControl<Switch>(view, "Drive along it").isOn);
  Press(view, SDLK_F);
  view.Advance(SECOND, false);
  CHECK(FoundControl<Switch>(view, "Drive along it").isOn);
  CHECK(view.MakeScene().camera.position.y < 700.0f);
}

TEST_CASE("a course's switches change its look, and nothing else") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {.along = 1.5f}, {}, "1-1");
  const Scene before = view.MakeScene();
  CHECK(before.skyLight == ace::render::FULL_LIGHT);
  CHECK(before.surroundings == nullptr);
  CHECK(before.hasGlow);
  CHECK_FALSE(before.shadows.has_value());
  FoundControl<Switch>(view, "Sky light").set(true);
  FoundControl<Switch>(view, "Reflections").set(true);
  FoundControl<Switch>(view, "Glow").set(false);
  const auto shadows = FoundControl<Choice>(view, "Shadows");
  CHECK(shadows.options.size() == ace::game::SHADOW_KINDS);
  CHECK(shadows.options.at(shadows.picked) == "Legacy");
  shadows.set(shadows.options.size() - 1);
  const Scene after = view.MakeScene();
  CHECK_FALSE(after.skyLight == ace::render::FULL_LIGHT);
  CHECK(after.surroundings != nullptr);
  CHECK_FALSE(after.hasGlow);
  CHECK(after.shadows.has_value());
  CHECK(after.camera.position == before.camera.position);
  // The next course has the same look.
  view.Step(1);
  CHECK(view.Subject() == "1-2");
  CHECK_FALSE(view.MakeScene().hasGlow);
  CHECK(view.Look().detail.shadows == ace::game::Shadows::EVERYTHING);
}

TEST_CASE("a machine stands on the road where the camera follows it") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {.along = 1.5f}, {}, "1-1");
  const std::size_t without = view.MakeScene().items.size();
  const auto* const mesh = [&] {
    std::vector<ace::render::SceneItem> items;
    models.With({}).Get("machine3.x").AddTo(items, {});
    return items.front().mesh;
  }();
  FoundControl<Choice>(view, "Machine").set(3);
  const auto distance = [&] {
    const Scene scene = view.MakeScene();
    const auto found =
        std::ranges::find(scene.items, mesh, &ace::render::SceneItem::mesh);
    REQUIRE(found != scene.items.end());
    const Vector3 way = found->placement.position - scene.camera.position;
    CHECK(Dot(way, scene.camera.orientation.forward) > 0.9f * Length(way));
    return Length(way);
  };
  // 90 ahead of the camera and 40 below it.
  CHECK_THAT(distance(), WithinAbs(98.5, 3.0));
  FoundControl<Slider>(view, "Segment").set(3.25f);
  CHECK_THAT(distance(), WithinAbs(98.5, 3.0));
  // It goes along to the next course, unlike one with a place of its own.
  view.Step(1);
  CHECK(FoundControl<Choice>(view, "Machine").picked == 3);
  FoundControl<Choice>(view, "Machine").set(0);
  view.Step(-1);
  FoundControl<Slider>(view, "Segment").set(1.5f);
  CHECK(view.MakeScene().items.size() == without);
  CourseView placed(models, {.machine = 2}, {}, "1-1");
  CHECK(FoundControl<Choice>(placed, "Machine").picked == 2);
  placed.Step(1);
  CHECK(FoundControl<Choice>(placed, "Machine").picked == 0);
}

TEST_CASE("a machine goes along to a view of another course") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {}, {}, "1-1");
  FoundControl<Choice>(view, "Machine").set(3);
  CourseView next(models, {}, view.Look(), "1-2");
  CHECK(FoundControl<Choice>(next, "Machine").picked == 3);
  // One with a place of its own doesn't: that was meant for its course.
  const CourseView placed(models, {.machine = 2}, {}, "1-1");
  CHECK(placed.Look().machine == 0);
}

TEST_CASE("a course that can't be read leaves the one before as it was") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {.along = 1.5f, .time = 7.0f}, {}, "1-1");
  const Scene before = view.MakeScene();
  ace::assets::WriteFile(courses.Path() / ace::assets::CourseFileName(0, 1),
                         "no course");
  CHECK_THROWS_AS(view.Step(1), ace::assets::DataError);
  // Neither does one whose models aren't there.
  ace::game::Course gated = ace::tests::RingCourse();
  gated.gates.push_back({.model = 2, .scale = {.x = 1.0f, .y = 1.0f}});
  ace::assets::WriteFile(courses.Path() / ace::assets::CourseFileName(0, 1),
                         ace::assets::WriteCourse(gated));
  CHECK_THROWS_AS(view.Step(1), ace::assets::DataError);
  CHECK(view.Subject() == "1-1");
  CHECK(FoundControl<Slider>(view, "Ticks").value == 7.0f);
  const Scene after = view.MakeScene();
  CHECK(after.camera.position == before.camera.position);
  CHECK(after.items.size() == before.items.size());
}

TEST_CASE("a course can have the enlarged textures, where there are any") {
  const ace::tests::TestGpu gpu;
  const MadeCourses courses;
  const auto kindOf = [](CourseView& view, std::string_view name) {
    const std::vector<UsedTexture> used = view.ReadTextures();
    const auto found = std::ranges::find(used, name, &UsedTexture::name);
    INFO("the texture " << name);
    REQUIRE(found != used.end());
    return found->kind;
  };
  {
    Models models(gpu.Get(), courses.Path());
    CourseView view(models, {}, {}, "1-1");
    CHECK(FoundControl<Choice>(view, "Textures").options.size() == 1);
  }
  std::filesystem::create_directories(courses.Path() / "enlarged");
  ace::assets::WriteFile(courses.Path() / "enlarged" / "sky1.bmp",
                         ace::tests::PlainBitmap(6, 4, 90));
  Models models(gpu.Get(), courses.Path());
  CourseView view(models, {}, {}, "1-1");
  CHECK(kindOf(view, "sky1.bmp") == UsedTexture::Kind::ORIGINAL);
  FoundControl<Choice>(view, "Textures").set(1);
  CHECK(FoundControl<Choice>(view, "Textures").picked == 1);
  CHECK(kindOf(view, "sky1.bmp") == UsedTexture::Kind::ENLARGED);
  CHECK(kindOf(view, "course1.bmp") == UsedTexture::Kind::ORIGINAL);
  CHECK(kindOf(view, "jboard.bmp") == UsedTexture::Kind::MISSING);
}
