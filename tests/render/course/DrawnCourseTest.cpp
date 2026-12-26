#include "game/MadeCourse.hpp"
#include "game/course/Road.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "render/course/CourseMesh.hpp"
#include "render/course/DrawnCourse.hpp"
#include "render/course/Effects.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using ace::game::Course;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::DrawnCourse;
using ace::render::ModelCache;
using ace::render::Placement;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::tests::MadeData;
using ace::tests::TestGpu;

namespace {

  const std::vector<std::string>& CourseModels() {
    static const std::vector<std::string> NAMES{
        "sky1.x", "ground1.x", "title.x", "titbar.x", "build1.x", "search.x",
    };
    return NAMES;
  }

  // The ring with a floor in the middle of its road.
  Course PavedRing() {
    Course ring = ace::tests::RingCourse();
    for (ace::game::CourseSegment& segment : ring.segments) {
      segment.surfaces.at(3) = 9;
    }
    return ring;
  }

  std::ptrdiff_t CountAt(const Scene& scene, const Vector3& scale) {
    return std::ranges::count_if(scene.items, [&](const SceneItem& item) {
      return item.placement.scale == scale;
    });
  }

  constexpr Vector3 GROUND{.x = 128'000.0f, .y = 128'000.0f, .z = 128'000.0f};
  constexpr Vector3 SKY{.x = 64'800.0f, .y = 40'500.0f, .z = 64'800.0f};

}  // namespace

TEST_CASE("the sky and the ground go along with the viewer") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const Scene scene =
      course.MakeScene({.x = 8100.0f, .y = 300.0f, .z = -100.0f}, {}, 0.0f);
  REQUIRE(CountAt(scene, GROUND) == 1);
  REQUIRE(CountAt(scene, SKY) == 1);
  for (const SceneItem& item : scene.items) {
    if (item.placement.scale == GROUND) {
      // In steps of 8,000.
      CHECK(item.placement.position == Vector3{.x = 8000.0f, .z = -8000.0f});
      // Its texture isn't stretched.
      CHECK(item.look.scaleU == 4.0f);
      CHECK(item.look.scaleV == 4.0f);
      // It has gone over into the haze where it meets the sky.
      CHECK(item.look.fog.value_or(ace::render::Fog{.end = SKY.x}).end <
            0.95f * SKY.x);
    }
    if (item.placement.scale == SKY) {
      CHECK(item.placement.position == Vector3{.x = 8100.0f, .z = -100.0f});
      CHECK_FALSE(item.look.fog.has_value());
      // Its foot, at 0, stays off the texture's edge, where the sky's top
      // would shine through; its top stays where it is.
      CHECK(item.look.moveV > 0.01f);
      CHECK(item.look.moveV < 0.03f);
      CHECK(item.look.scaleV + item.look.moveV == 1.0f);
    }
  }
}

TEST_CASE("without a picture for what is above, the sky is drawn whole") {
  using ace::render::TextureSet;
  const TestGpu gpu;
  const MadeData data(CourseModels(), {"sky1.bmp"});
  const auto partsOf = [&](TextureSet set) {
    ModelCache models(gpu.Get(), data.Path(), set);
    const DrawnCourse course(gpu.Get(), PavedRing(), models);
    return CountAt(course.MakeOpenGround({}, {}), SKY);
  };
  ace::assets::WriteFile(data.Path() / "models" / "sky1.x",
                         ace::tests::SkyOfTwo());
  CHECK(partsOf(TextureSet::ENLARGED) == 1);
  std::filesystem::create_directories(data.Path() / "enlarged");
  ace::assets::WriteFile(data.Path() / "enlarged" / "skytop1.bmp",
                         ace::tests::PlainBitmap(8, 8, 20));
  CHECK(partsOf(TextureSet::ENLARGED) == 2);
  CHECK(partsOf(TextureSet::ORIGINAL) == 1);
  // Nor is one divided that is a single triangle from the ground up.
  ace::assets::WriteFile(data.Path() / "models" / "sky1.x",
                         ace::tests::MADE_MODEL);
  CHECK(partsOf(TextureSet::ENLARGED) == 1);
}

TEST_CASE("what is above has its picture as it is, and the rest its own") {
  const TestGpu gpu;
  const MadeData data(CourseModels(), {"sky1.bmp"});
  std::filesystem::create_directories(data.Path() / "enlarged");
  ace::assets::WriteFile(data.Path() / "enlarged" / "skytop1.bmp",
                         ace::tests::PlainBitmap(8, 8, 20));
  ace::assets::WriteFile(data.Path() / "models" / "sky1.x",
                         ace::tests::SkyOfTwo());
  ModelCache models(gpu.Get(), data.Path(), ace::render::TextureSet::ENLARGED);
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const Scene scene = course.MakeOpenGround({.x = 8100.0f, .y = 30.0f}, {});
  std::vector<SceneItem> sky;
  std::ranges::copy_if(
      scene.items, std::back_inserter(sky),
      [](const SceneItem& item) { return item.placement.scale == SKY; });
  REQUIRE(sky.size() == 2);
  const auto* const top = models.Textures().FindAdded("skytop1.bmp");
  REQUIRE(top != nullptr);
  CHECK(sky.at(0).texture != top);
  CHECK(sky.at(0).texture != nullptr);
  CHECK(sky.at(0).look.moveV > 0.01f);
  CHECK(sky.at(1).texture == top);
  CHECK(sky.at(1).look.moveV == 0.0f);
  CHECK(sky.at(1).look.scaleV == 1.0f);
  for (const SceneItem& item : sky) {
    CHECK(item.placement.position == Vector3{.x = 8100.0f});
    CHECK_FALSE(item.look.fog.has_value());
  }
}

TEST_CASE("everything is drawn, however far away it is") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings.push_back({.position = 0.5f});
  const DrawnCourse course(gpu.Get(), ring, models,
                           {{.position = 1.0f, .sideways = 2000.0f}});
  // The largest course is 52,000 units across.
  for (const float x : {0.0f, 8000.0f, 20'000.0f, 52'000.0f}) {
    CAPTURE(x);
    Scene scene = course.MakeScene({.x = x}, {}, 0.0f);
    // Ground, sky, two parts of the sign, four road pieces and a building.
    CHECK(scene.items.size() == 9);
    course.AddSearchlights(scene, 0.0f);
    CHECK(scene.items.size() == 10);
    // Nothing of it is behind the sky, and the sky not too far to be drawn.
    CHECK(x < 0.95f * SKY.x);
    CHECK(Length(Vector3{.x = SKY.x, .y = SKY.y}) < scene.camera.far);
  }
}

TEST_CASE("the ground and the sky are drawn after what hides them") {
  // Where something stands before them, a graphics processor then has no
  // work with them. Light is added to what is there, so it comes later.
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings.push_back({.position = 0.5f});
  ring.zones.push_back({.segment = 1, .end = 0.1f, .right = 1.0f});
  const DrawnCourse course(gpu.Get(), ring, models);
  const Scene scene = course.MakeScene({}, {}, 0.0f);
  const auto placeOf = [&](const auto& is) {
    return std::ranges::find_if(scene.items, is) - scene.items.begin();
  };
  const auto ground = placeOf(
      [](const SceneItem& item) { return item.placement.scale == GROUND; });
  // The sign's two parts, four pieces of road and a building before them.
  CHECK(ground == 7);
  CHECK(placeOf([](const SceneItem& item) {
          return item.placement.scale == SKY;
        }) == 8);
  CHECK(placeOf([](const SceneItem& item) {
          return item.look.blend == Blend::ADD;
        }) == 9);
}

TEST_CASE("the open ground is only that, and the sky") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const Scene scene = course.MakeOpenGround({.y = 50.0f}, {});
  CHECK(scene.items.size() == 2);
  CHECK(CountAt(scene, GROUND) == 1);
  CHECK(CountAt(scene, SKY) == 1);
}

TEST_CASE("the start sign can stand another way, but not its bar") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const ace::math::Pose turned{
      .position = {.x = 10.0f, .y = 20.0f},
      .orientation = ace::math::AroundY(1.0f),
  };
  const auto at = [&](const Scene& scene) {
    return std::ranges::count_if(scene.items, [&](const SceneItem& item) {
      return item.placement.position == turned.position &&
             item.placement.orientation == turned.orientation;
    });
  };
  const Scene usual = course.MakeScene({}, {}, 0.0f);
  const Scene other = course.MakeScene({}, {}, 0.0f, turned);
  CHECK(at(usual) == 0);
  CHECK(at(other) == 1);
  CHECK(other.items.size() == usual.items.size());
}

TEST_CASE("the course is fogged and the searchlights shine") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models,
                           {{.position = 1.0f, .sideways = 2000.0f}});
  Scene scene = course.MakeScene({}, {}, 0.0f);
  // All but the sky.
  CHECK(std::ranges::count_if(scene.items, [](const SceneItem& item) {
          return !item.look.fog.has_value();
        }) == 1);
  course.AddSearchlights(scene, 0.0f);
  CHECK(scene.items.back().look.blend == Blend::ADD);
  CHECK(scene.items.back().placement.position.y == 0.0f);
}

TEST_CASE("a searchlight's beam has soft edges, from wherever one looks") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  // It stands at (3000, 0, 0) and leans only a little, for now.
  const DrawnCourse course(gpu.Get(), PavedRing(), models,
                           {{.position = 2.0f, .sideways = -2000.0f}});
  ace::render::PictureRenderer renderer(gpu.Get());
  constexpr std::uint32_t WIDTH = 256;
  constexpr std::uint32_t HEIGHT = 16;
  const Vector3 middle{.x = 3000.0f, .y = 4000.0f};
  for (const float around : {0.0f, 1.0f, 2.5f, 4.0f}) {
    CAPTURE(around);
    // From 2,000 units away, where it is 267 wide: some 70 pixels of these.
    const ace::math::Orientation facing = ace::math::AroundY(around);
    Scene scene;
    scene.camera = {
        .position = middle - 2000.0f * facing.forward,
        .orientation = facing,
        .halfHeight = 0.015f,
    };
    course.AddSearchlights(scene, 0.0f);
    REQUIRE(scene.items.size() == 1);
    const ace::assets::Picture picture = renderer.Draw(scene, WIDTH, HEIGHT);
    std::vector<int> across;
    across.reserve(WIDTH);
    for (std::size_t x = 0; x < WIDTH; ++x) {
      // Its blue.
      across.push_back(
          picture.pixels.at((picture.height / 2 * picture.width + x) *
                                ace::assets::Picture::BYTES_PER_PIXEL +
                            2));
    }
    const auto brightest = std::ranges::max_element(across);
    CHECK(*brightest > 50);
    CHECK(across.front() == 0);
    CHECK(across.back() == 0);
    // Up to its middle and down again, and nowhere by a visible step.
    CHECK(std::is_sorted(across.begin(), brightest));
    CHECK(std::is_sorted(brightest, across.end(), std::greater()));
    int steepest = 0;
    for (std::size_t x = 1; x < across.size(); ++x) {
      steepest = std::max(steepest, std::abs(across.at(x) - across.at(x - 1)));
    }
    CHECK(steepest <= *brightest / 10);
    // As wide as it should be there, less its faint edges.
    const auto lit = std::ranges::count_if(across, [](int v) { return v > 5; });
    CHECK(lit > 40);
    CHECK(lit < 72);
  }
}

namespace {

  // Four walls of a sky, near enough to be drawn at their corners too, seen
  // from inside, with a quarter of the picture on each: towards x, z, -x and
  // -z.
  std::string SkyOfFourWalls() {
    struct Corner {
      float x = 0.0f;
      float z = 0.0f;
    };
    constexpr std::array<Corner, 4> CORNERS{
        {
            {.x = 0.8f, .z = -0.8f},
            {.x = 0.8f, .z = 0.8f},
            {.x = -0.8f, .z = 0.8f},
            {.x = -0.8f, .z = -0.8f},
        },
    };
    std::string places;
    std::string faces;
    std::string pictures;
    std::string normals;
    std::string materials;
    for (std::size_t wall = 0; wall < CORNERS.size(); ++wall) {
      const bool isLast = wall + 1 == CORNERS.size();
      for (std::size_t side = 0; side < 2; ++side) {
        const auto [x, z] = CORNERS.at((wall + side) % CORNERS.size());
        const float u = 0.25f * static_cast<float>(wall + side);
        const char* const end = isLast && side == 1 ? ";;\n" : ";,\n";
        places += std::format("{:.1f};0.0;{:.1f};,\n{:.1f};1.0;{:.1f}{}", x, z,
                              x, z, end);
        pictures += std::format("{:.2f};1.0;,\n{:.2f};0.0{}", u, u, end);
      }
      const std::size_t at = 4 * wall;
      const char* const end = isLast ? ";;\n" : ";,\n";
      // Clockwise from inside, where the next corner is on the left.
      faces += std::format("3;{},{},{};,\n3;{},{},{}{}", at, at + 2, at + 3, at,
                           at + 3, at + 1, end);
      normals += std::format("3;0,0,0;,\n3;0,0,0{}", end);
      materials += isLast ? "0,0;;\n" : "0,0,";
    }
    return std::format(
        "xof 0302txt 0032\nMesh {{\n16;\n{}8;\n{}MeshNormals {{\n1;\n"
        "0.0;1.0;0.0;;\n8;\n{}}}\nMeshTextureCoords {{\n16;\n{}}}\n"
        "MeshMaterialList {{\n1;\n8;\n{}Material {{\n1.0;1.0;1.0;1.0;;\n"
        "1.0;\n0.0;0.0;0.0;;\n0.0;0.0;0.0;;\n}}\n}}\n}}\n",
        places, faces, normals, pictures, materials);
  }

  using Rgb = std::array<int, 3>;
  constexpr std::array<Rgb, 4> QUARTERS{
      {{250, 0, 0}, {0, 250, 0}, {0, 0, 250}, {250, 250, 0}},
  };

  // A bitmap with a color for each quarter of its width.
  std::vector<std::uint8_t> FourColors() {
    constexpr std::uint32_t SIDE = 64;
    constexpr std::size_t HEADER = 54;
    std::vector<std::uint8_t> bitmap = ace::tests::PlainBitmap(SIDE, SIDE, 0);
    for (std::size_t i = 0; i < std::size_t{SIDE} * SIDE; ++i) {
      const Rgb& color = QUARTERS.at(i % SIDE / (SIDE / 4));
      for (std::size_t part = 0; part < color.size(); ++part) {
        // Blue first.
        bitmap.at(HEADER + 3 * i + 2 - part) =
            static_cast<std::uint8_t>(color.at(part));
      }
    }
    return bitmap;
  }

  // The middle of a picture of this scene, as which of its colors are there.
  std::array<bool, 3> ColorsSeen(ace::render::PictureRenderer& renderer,
                                 const Scene& scene) {
    constexpr std::uint32_t SIDE = 16;
    const ace::assets::Picture picture = renderer.Draw(scene, SIDE, SIDE);
    std::array<bool, 3> seen{};
    for (std::size_t part = 0; part < seen.size(); ++part) {
      seen.at(part) =
          picture.pixels.at((SIDE / 2 * SIDE + SIDE / 2) *
                                ace::assets::Picture::BYTES_PER_PIXEL +
                            part) > 100;
    }
    return seen;
  }

}  // namespace

TEST_CASE("a mirror shows the sky that is drawn there") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ace::assets::WriteFile(data.Path() / "models" / "sky1.x", SkyOfFourWalls());
  ace::assets::WriteFile(data.Path() / "textures" / "sky1.bmp", FourColors());
  ace::assets::WriteFile(data.Path() / "textures" / "ground1.bmp",
                         ace::tests::PlainBitmap(8, 8, 0));
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  ace::render::PictureRenderer renderer(gpu.Get());
  // A black panel that looks along -z.
  const auto corner = [](float x, float y) {
    return ace::render::Vertex{
        .position = {.x = x, .y = y},
        .normal = {.z = -1.0f},
        .color = {},
    };
  };
  const std::vector<ace::render::Vertex> corners{
      corner(-1, -1), corner(-1, 1), corner(1, 1),
      corner(-1, -1), corner(1, 1),  corner(1, -1),
  };
  const ace::render::Mesh panel(gpu.Get(), corners);
  std::set<std::array<bool, 3>> colors;
  for (int i = 0; i < 12; ++i) {
    // Never within nine degrees of a corner: what is mirrored is soft.
    const float around = 0.1f + static_cast<float>(i) * 0.5236f;
    CAPTURE(i);
    const Vector3 way = ace::math::Normalized(
        {.x = std::sin(around), .y = 0.35f, .z = std::cos(around)});
    const Vector3 viewer{.y = 300.0f};
    const Scene direct =
        course.MakeOpenGround(viewer, ace::math::Facing({}, way));
    // Someone who looks another way, at a panel that turns the look there.
    const Vector3 looks = ace::math::Normalized({
        .x = std::sin(around + 2.0f),
        .y = 0.1f,
        .z = std::cos(around + 2.0f),
    });
    Scene mirrored =
        course.MakeOpenGround(viewer, ace::math::Facing({}, looks));
    REQUIRE(mirrored.surroundings != nullptr);
    mirrored.items.assign(
        1, {
               .mesh = &panel,
               .placement =
                   {
                       .position = viewer + 100.0f * looks,
                       .orientation = ace::math::Facing({}, looks - way),
                       .scale = {.x = 60.0f, .y = 60.0f, .z = 60.0f},
                   },
               .look =
                   {
                       .shading = ace::render::Shading::SMOOTH,
                       .mirror =
                           ace::render::Mirror{.before = 1.0f, .along = 1.0f},
                   },
           });
    const auto seen = ColorsSeen(renderer, direct);
    CHECK(ColorsSeen(renderer, mirrored) == seen);
    colors.insert(seen);
  }
  // It has been all round.
  CHECK(colors.size() == 4);
}

TEST_CASE("there is something to mirror only where there is a sky") {
  const TestGpu gpu;
  const MadeData data(CourseModels(), {"sky1.bmp", "ground1.bmp"});
  ModelCache models(gpu.Get(), data.Path());
  const auto has = [&](const ace::game::Detail& detail) {
    const DrawnCourse course(gpu.Get(), PavedRing(), models, {}, {}, detail);
    const bool inRace = course.MakeScene({}, {}, 0.0f).surroundings != nullptr;
    CHECK((course.MakeOpenGround({}, {}).surroundings != nullptr) == inRace);
    return inRace;
  };
  CHECK(has({}));
  // Whatever light the course is in.
  CHECK(has({.skyLight = false}));
  CHECK_FALSE(has({.reflections = false}));
  CHECK_FALSE(has({.sky = false}));
}

TEST_CASE("only the machine itself mirrors, and less of the sky in a tunnel") {
  const TestGpu gpu;
  const MadeData data({"machine3.x", "backfire.x"});
  ModelCache models(gpu.Get(), data.Path());
  const auto mirrorsWith = [&](float skyOver) {
    std::vector<SceneItem> items;
    AddMachine(items, models, 3, {}, 1.0f, 0.0f, std::nullopt, skyOver);
    REQUIRE(items.size() == 2);
    CHECK_FALSE(items.at(1).look.mirror.has_value());
    return items.at(0).look.mirror.value_or(ace::render::Mirror{});
  };
  const ace::render::Mirror open = mirrorsWith(1.0f);
  const ace::render::Mirror mouth = mirrorsWith(0.5f);
  const ace::render::Mirror tunnel = mirrorsWith(0.0f);
  CHECK(open.before > 0.0f);
  CHECK(open.along > open.before);
  CHECK(mouth.before == 0.5f * open.before);
  CHECK(mouth.along == 0.5f * open.along);
  CHECK(tunnel.before == 0.0f);
  CHECK(tunnel.along == 0.0f);
  // The light's spot stays as it is.
  CHECK(tunnel.power == open.power);
  CHECK(tunnel.bend == open.bend);
}

TEST_CASE("a machine has its flame behind it") {
  const TestGpu gpu;
  const MadeData data({"machine3.x", "backfire.x"});
  ModelCache models(gpu.Get(), data.Path());
  std::vector<SceneItem> items;
  AddMachine(items, models, 3, {.position = {.y = 50.0f}}, 1.0f, 0.0f);
  REQUIRE(items.size() == 2);
  CHECK(items.at(0).placement.position == Vector3{.y = 50.0f});
  CHECK(items.at(0).placement.scale ==
        Vector3{.x = 18.0f, .y = 18.0f, .z = 18.0f});
  CHECK(items.at(1).placement.position == Vector3{.y = 58.0f, .z = -18.0f});
  CHECK(items.at(1).look.blend == Blend::ADD);
}

TEST_CASE("a flame that reaches farther keeps its place and its texture") {
  const TestGpu gpu;
  const MadeData data({"machine3.x", "backfire.x"});
  ModelCache models(gpu.Get(), data.Path());
  const auto flameWith = [&](float reach) {
    std::vector<SceneItem> items;
    AddMachine(items, models, 3, {}, 1.0f, 0.0f, std::nullopt, 1.0f, reach);
    REQUIRE(items.size() == 2);
    return items.at(1);
  };
  const SceneItem usual = flameWith(1.0f);
  const SceneItem longer = flameWith(1.5f);
  CHECK(longer.placement.scale.z == 1.5f * usual.placement.scale.z);
  CHECK(longer.placement.scale.x == usual.placement.scale.x);
  CHECK(longer.placement.position == usual.placement.position);
  // As much light as a longer one can add without turning white.
  CHECK(usual.look.tint == ace::render::WHITE);
  CHECK(longer.look.tint.red > 0.8f);
  CHECK(longer.look.tint.red < 0.83f);
}

namespace {

  // What a course adds for the shadow of machine 3, which is so high above
  // the original's place for it, or has none.
  std::vector<SceneItem> ShadowItems(ace::game::Shadows kind,
                                     std::optional<float> high,
                                     float skyOver = 1.0f) {
    const TestGpu gpu;
    const MadeData data({
        "title.x",
        "titbar.x",
        "sky1.x",
        "ground1.x",
        "shadow3.x",
        "machine3.x",
    });
    ModelCache models(gpu.Get(), data.Path());
    const DrawnCourse course(gpu.Get(), PavedRing(), models, {}, {},
                             {.shadows = kind});
    constexpr Vector3 PLACE{.x = 7.0f, .y = 18.0f};
    Scene scene;
    course.AddShadow(
        scene, models, 3,
        course.Lowered({.position = PLACE + Vector3{.y = high.value_or(0.0f)}}),
        high ? std::optional(Placement{.position = PLACE}) : std::nullopt,
        skyOver);
    // What they point to is gone.
    for (SceneItem& item : scene.items) {
      item.mesh = nullptr;
    }
    return scene.items;
  }

}  // namespace

TEST_CASE("a machine's shadow is the one the player picked") {
  using ace::game::Shadows;
  constexpr float DRIVING = 2.0f;
  CHECK(ShadowItems(Shadows::OFF, DRIVING).empty());
  // The original's: its model, black, right below the machine.
  const auto legacy = ShadowItems(Shadows::LEGACY, DRIVING);
  REQUIRE(legacy.size() == 1);
  CHECK(legacy.at(0).placement.position == Vector3{.x = 7.0f, .y = 18.0f});
  CHECK(legacy.at(0).placement.scale ==
        Vector3{.x = 20.0f, .y = 20.0f, .z = 20.0f});
  CHECK(legacy.at(0).look.tint == ace::render::Color{});
  CHECK(legacy.at(0).look.blend == Blend::COVER);
  // The soft one lies on the road, over the pads, and only darkens it.
  const auto soft = ShadowItems(Shadows::SOFT, DRIVING);
  REQUIRE(soft.size() == 1);
  CHECK(soft.at(0).placement.position == Vector3{.x = 7.0f, .y = 6.5f});
  CHECK(soft.at(0).look.blend == Blend::SHADE);
  CHECK(soft.at(0).texture != nullptr);
  // No road, no shadow on it.
  for (const Shadows kind : {Shadows::LEGACY, Shadows::SOFT}) {
    CHECK(ShadowItems(kind, std::nullopt).empty());
  }
}

namespace {

  // Looks straight down on places all along BankedBend's bend, as a course is
  // drawn with one kind of shadows.
  class BendFromAbove {
  public:
    static constexpr int PLACES = 40;
    static constexpr std::uint32_t SIZE = 32;

    explicit BendFromAbove(ace::game::Shadows shadows)
        : course(gpu.Get(), bend, models, {}, {},
                 {.sky = false, .shadows = shadows}) {}

    // Where something is so high over the road the game drives on.
    [[nodiscard]] Placement At(int number, float height) const {
      ace::game::RoadPlace place =
          ace::game::PlaceOnRoad((static_cast<float>(number) + 0.5f) / PLACES,
                                 ace::game::ROAD_MIDDLE, height);
      place.across = 0.2f + 0.15f * static_cast<float>(number % 5);
      return {
          .position = PositionInWorld(bend, place),
          .orientation = RoadOrientation(bend, place),
      };
    }

    // How many of the 144 pixels in the middle show a plate of 50 by 50 there,
    // which covers more than those.
    int Seen(const Placement& place) {
      Scene scene =
          course.MakeScene(place.position + 100.0f * place.orientation.up,
                           {
                               .right = place.orientation.right,
                               .up = place.orientation.forward,
                               .forward = -1.0f * place.orientation.up,
                           },
                           0.0f);
      scene.hasGlow = false;
      scene.shadows.reset();
      scene.camera.halfHeight = 0.5f;
      scene.items.push_back({
          .mesh = &plate,
          .placement = place,
          .look = {.tint = {.red = 0.0f, .green = 1.0f, .blue = 0.0f}},
      });
      const ace::assets::Picture picture = renderer.Draw(scene, SIZE, SIZE);
      int seen = 0;
      for (std::size_t y = 10; y < 22; ++y) {
        for (std::size_t x = 10; x < 22; ++x) {
          const std::size_t at =
              (y * SIZE + x) * ace::assets::Picture::BYTES_PER_PIXEL;
          const bool isPlate = picture.pixels.at(at) == 0 &&
                               picture.pixels.at(at + 1) == 255 &&
                               picture.pixels.at(at + 2) == 0;
          seen += isPlate ? 1 : 0;
        }
      }
      return seen;
    }

    [[nodiscard]] const DrawnCourse& Drawn() const {
      return course;
    }

  private:
    static std::vector<ace::render::Vertex> Plate() {
      constexpr float HALF = 25.0f;
      std::vector<ace::render::Vertex> corners;
      for (const auto& [x, z] : std::initializer_list<std::pair<float, float>>{
               {-HALF, -HALF},
               {-HALF, HALF},
               {HALF, HALF},
               {-HALF, -HALF},
               {HALF, HALF},
               {HALF, -HALF},
           }) {
        corners.push_back({
            .position = {.x = x, .z = z},
            .normal = {.y = 1.0f},
        });
      }
      return corners;
    }

    TestGpu gpu;
    MadeData data{CourseModels()};
    ModelCache models{gpu.Get(), data.Path()};
    Course bend = ace::tests::BankedBend();
    DrawnCourse course;
    ace::render::Mesh plate{gpu.Get(), Plate()};
    ace::render::PictureRenderer renderer{gpu.Get()};
  };

  constexpr int ALL_SEEN = 144;

}  // namespace

TEST_CASE("a machine is drawn lower and still over the road in a bend") {
  using ace::game::Shadows;
  const Shadows kind = GENERATE(Shadows::OFF, Shadows::LEGACY, Shadows::SOFT,
                                Shadows::MACHINES, Shadows::EVERYTHING);
  CAPTURE(static_cast<int>(kind));
  BendFromAbove bend(kind);
  constexpr float MACHINES_HEIGHT = 20.0f;
  for (int i = 0; i < BendFromAbove::PLACES; ++i) {
    CAPTURE(i);
    const Placement machine = bend.Drawn().Lowered(bend.At(i, MACHINES_HEIGHT));
    CHECK(bend.Seen(machine) == ALL_SEEN);
  }
}

TEST_CASE("only our shadows have the road drawn close to the game's curve") {
  using ace::game::Shadows;
  const auto [kind, isClose] = GENERATE(table<Shadows, bool>({
      {Shadows::OFF, false},
      {Shadows::LEGACY, false},
      {Shadows::SOFT, true},
      {Shadows::MACHINES, true},
      {Shadows::EVERYTHING, true},
  }));
  CAPTURE(static_cast<int>(kind));
  BendFromAbove bend(kind);
  // What is so little over the curve is under the original's rows in places.
  constexpr float LOW = 3.0f;
  int hidden = 0;
  for (int i = 0; i < BendFromAbove::PLACES; ++i) {
    hidden += bend.Seen(bend.At(i, LOW)) < ALL_SEEN ? 1 : 0;
  }
  CHECK((hidden == 0) == isClose);
}

TEST_CASE("a pad lies close over the road wherever that is close") {
  using ace::game::Shadows;
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course bend = ace::tests::BankedBend();
  bend.zones = {{.segment = 0, .end = 1.0f, .right = 1.0f}};
  const auto reachOfPad = [&](Shadows kind) {
    const DrawnCourse course(gpu.Get(), bend, models, {}, {},
                             {.shadows = kind});
    const Scene scene = course.MakeScene({}, {}, 0.0f);
    const auto pad = std::ranges::find_if(scene.items, [](const auto& item) {
      return item.look.blend == Blend::ADD && item.look.rushesPast;
    });
    REQUIRE(pad != scene.items.end());
    return pad->mesh->Around().radius;
  };
  // The original's goes straight from one end of the bend to the other. One
  // that follows the bend has its corners elsewhere.
  CHECK(reachOfPad(Shadows::LEGACY) == reachOfPad(Shadows::OFF));
  for (const Shadows kind : {
           Shadows::SOFT,
           Shadows::MACHINES,
           Shadows::EVERYTHING,
       }) {
    CHECK(reachOfPad(kind) > reachOfPad(Shadows::OFF) + 1.0f);
  }
}

TEST_CASE("a machine is drawn lower with our shadows, but not with the old") {
  using ace::game::Shadows;
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  // On a road that leans: what is up there isn't the world's y.
  const Placement machine{
      .position = {.x = 20.0f, .y = 500.0f, .z = 7.0f},
      .orientation = ace::math::AroundZ(1.0f),
  };
  const Vector3 up = machine.orientation.up;
  for (const Shadows kind : {
           Shadows::OFF,
           Shadows::LEGACY,
           Shadows::SOFT,
           Shadows::MACHINES,
           Shadows::EVERYTHING,
       }) {
    CAPTURE(static_cast<int>(kind));
    const DrawnCourse course(gpu.Get(), PavedRing(), models, {}, {},
                             {.shadows = kind});
    const Placement drawn = course.Lowered(machine);
    const float lower = Dot(machine.position - drawn.position, up);
    if (kind == Shadows::OFF || kind == Shadows::LEGACY) {
      CHECK(drawn.position == machine.position);
    } else {
      // Its underside stays over the road, also as it leans and lands.
      CHECK(lower > 0.0f);
      CHECK(lower < 20.0f - 4.1f);
      // Straight down, not to a side.
      CHECK(Length(machine.position - drawn.position - lower * up) < 1e-4f);
    }
    CHECK(drawn.orientation == machine.orientation);
    // One that has fallen off lies on the ground, not in it.
    Placement fallen = machine;
    fallen.position.y = 0.0f;
    CHECK(course.Lowered(fallen).position == fallen.position);
    // Nor on the last units before that.
    fallen = {.position = {.y = 5.0f}};
    CHECK(course.Lowered(fallen).position.y >= 0.0f);
    CHECK(course.Lowered(fallen).position.y <= 5.0f);
  }
}

TEST_CASE("a soft shadow gets weaker and wider the higher a machine flies") {
  using ace::game::Shadows;
  float dark = 1.0f;
  float wide = 0.0f;
  for (const float high : {2.0f, 40.0f, 100.0f}) {
    const auto items = ShadowItems(Shadows::SOFT, high);
    REQUIRE(items.size() == 1);
    CHECK(items.at(0).look.tint.red < dark);
    CHECK(items.at(0).placement.scale.x > wide);
    dark = items.at(0).look.tint.red;
    wide = items.at(0).placement.scale.x;
  }
  CHECK(ShadowItems(Shadows::SOFT, 500.0f).empty());
  // At once, not only from as high as the machine is drawn lower.
  CHECK(ShadowItems(Shadows::SOFT, 10.0f).at(0).look.tint.red <
        ShadowItems(Shadows::SOFT, 2.0f).at(0).look.tint.red);
}

TEST_CASE("a soft shadow makes room for the one the sky's light throws") {
  using ace::game::Shadows;
  const auto darkness = [](Shadows kind, float skyOver) {
    const auto items = ShadowItems(kind, 2.0f, skyOver);
    REQUIRE(items.size() == 1);
    return items.at(0).look.tint.red;
  };
  const float alone = darkness(Shadows::SOFT, 1.0f);
  CHECK(darkness(Shadows::SOFT, 0.0f) == alone);
  for (const Shadows kind : {
           Shadows::MACHINES,
           Shadows::EVERYTHING,
       }) {
    CHECK(darkness(kind, 1.0f) < 0.7f * alone);
    // In a tunnel there is no sky to throw another.
    CHECK(darkness(kind, 0.0f) == alone);
  }
}

TEST_CASE("the flames, the pads and the road's lamps glow, if anything does") {
  const TestGpu gpu;
  const MadeData data({
      "sky1.x",
      "ground1.x",
      "title.x",
      "titbar.x",
      "search.x",
      "machine1.x",
      "backfire.x",
  });
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.zones.push_back({.segment = 1, .end = 0.1f, .right = 1.0f});
  // Lamps on the walls of one of its four pieces.
  ring.segments.at(2).surfaces.at(2) = 4;
  const DrawnCourse course(gpu.Get(), ring, models,
                           {{.position = 1.0f, .sideways = 2000.0f}});
  Scene scene = course.MakeScene({}, {}, 0.0f);
  CHECK(scene.hasGlow);
  const auto glowing = [&scene] {
    return std::ranges::count_if(scene.items, [](const SceneItem& item) {
      return item.look.glow > 0.0f;
    });
  };
  // The piece with the lamps, only where they are, and the pads.
  CHECK(glowing() == 2);
  CHECK(std::ranges::count_if(scene.items, [](const SceneItem& item) {
          return item.look.glowsInPlaces;
        }) == 1);
  AddMachine(scene.items, models, 1, {}, 1.0f, 0.0f);
  // The flame, not the machine.
  CHECK(glowing() == 3);
  CHECK(scene.items.back().look.glow > 0.0f);
  // Nor the searchlights.
  course.AddSearchlights(scene, 0.0f);
  CHECK(glowing() == 3);

  const DrawnCourse plain(gpu.Get(), ring, models, {}, {}, {.glow = false});
  CHECK_FALSE(plain.MakeScene({}, {}, 0.0f).hasGlow);
}

TEST_CASE("the course and the ground stand in the light of their sky") {
  const TestGpu gpu;
  std::vector<std::string> names = CourseModels();
  names.insert(names.end(), {"gate1.x", "machine1.x", "backfire.x"});
  const MadeData data(names);
  // 16 pixels a row, so nothing fills them up: blue, green, red.
  std::vector<std::uint8_t> red = ace::tests::PlainBitmap(16, 16, 60);
  for (std::size_t at = 54 + 2; at < red.size(); at += 3) {
    red.at(at) = 200;
  }
  ace::assets::WriteFile(data.Path() / "textures" / "sky1.bmp", red);
  ace::assets::WriteFile(data.Path() / "textures" / "ground1.bmp",
                         ace::tests::PlainBitmap(16, 16, 80));
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings = {{.position = 1.0f}};
  ring.gates = {{.position = 2.0f, .scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f}}};
  ring.zones.push_back({.segment = 1, .end = 0.1f, .right = 1.0f});
  // It has lamps of its own, and no sky.
  ring.segments.at(2).kind = ace::game::RoadKind::TUNNEL;
  const std::vector<ace::game::Searchlight> beams{{.position = 1.0f}};
  const auto draw = [&](const ace::game::Detail& detail) {
    const DrawnCourse course(gpu.Get(), ring, models, beams, {}, detail);
    Scene scene = course.MakeScene({}, {}, 0.0f);
    AddMachine(scene.items, models, 1, {}, 1.0f, 0.0f);
    course.AddSearchlights(scene, 0.0f);
    return scene;
  };
  const auto underSky = [](const Scene& scene) {
    return std::ranges::count_if(scene.items, [](const SceneItem& item) {
      return item.look.isUnderSky;
    });
  };
  const Scene lit = draw({});
  // Three pieces of road, the gate, the building and the ground: not the
  // tunnel, the sky, the pad, the flame or the searchlight.
  CHECK(std::ranges::count_if(lit.items, [](const SceneItem& item) {
          return item.look.isUnderSky &&
                 item.look.shading == ace::render::Shading::UNLIT;
        }) == 3 + 1 + 1 + 1);
  CHECK(lit.skyLight.above.red > 1.2f * lit.skyLight.above.blue);
  // The machine and the sign too, as bright as they were.
  CHECK(lit.light.above.red > 1.2f * lit.light.above.blue);
  CHECK(lit.light.direction == lit.skyLight.direction);
  // What stands before all that, the doors, isn't under the sky: they are
  // the same on every screen.
  const Vector3 original = ace::render::CourseLight(ring).forward;
  CHECK(lit.frontLight == ace::render::Light{.direction = original});

  // The original has none of it, and there is none without a sky.
  constexpr ace::game::Detail OLD_LIGHT{.skyLight = false};
  constexpr ace::game::Detail NO_SKY{.sky = false};
  for (const ace::game::Detail& detail : {OLD_LIGHT, NO_SKY}) {
    const Scene plain = draw(detail);
    CHECK(underSky(plain) == 0);
    // Down from the right.
    CHECK(plain.light == ace::render::Light{.direction = original});
  }
  const DrawnCourse course(gpu.Get(), ring, models);
  CHECK(underSky(course.MakeOpenGround({}, {})) == 1);
}

TEST_CASE("the player's flame lights the course around it") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings = {{.position = 1.0f}};
  const DrawnCourse course(gpu.Get(), ring, models);
  Scene scene = course.MakeScene({}, {}, 0.0f);
  // Heading for +x at its best, and one that pushes half as hard.
  const Placement machine{
      .position = {.x = 100.0f, .y = 20.0f, .z = 300.0f},
      .orientation = ace::math::AroundY(1.57079633f),
  };
  course.AddFlameLight(scene, machine, 1.0f);
  REQUIRE(scene.pointLight.has_value());
  const auto light = scene.pointLight.value_or(ace::render::PointLight{});
  CHECK(light.position.x < 80.0f);
  CHECK(light.position.x > 40.0f);
  CHECK(std::abs(light.position.z - 300.0f) < 0.1f);
  // Blue as the flame is.
  CHECK(light.color.blue > light.color.green);
  CHECK(light.color.green > light.color.red);
  Scene half = course.MakeScene({}, {}, 0.0f);
  course.AddFlameLight(half, machine, 0.5f);
  CHECK(half.pointLight.value_or(ace::render::PointLight{}).color.blue ==
        0.5f * light.color.blue);
  // It falls on the road and what stands there, not on the sky, and the
  // ground is too far below to matter.
  CHECK(std::ranges::count_if(scene.items, [](const SceneItem& item) {
          return item.look.catchesLight;
        }) == 4 + 2 + 1);

  // A machine that doesn't push has no flame, and without the glow there is
  // no light.
  Scene still = course.MakeScene({}, {}, 0.0f);
  course.AddFlameLight(still, machine, 0.0f);
  CHECK_FALSE(still.pointLight.has_value());
  const DrawnCourse plain(gpu.Get(), ring, models, {}, {}, {.glow = false});
  Scene dark = plain.MakeScene({}, {}, 0.0f);
  plain.AddFlameLight(dark, machine, 1.0f);
  CHECK_FALSE(dark.pointLight.has_value());
}

TEST_CASE("the others' flames cast a soft spot of light on the road") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  Scene scene = course.MakeScene({}, {}, 0.0f);
  const std::size_t before = scene.items.size();
  // Its shadow is 18 above the road, which leans here; the machine heads for
  // +x.
  const Placement shadow{
      .position = {.x = 100.0f, .y = 18.0f, .z = 300.0f},
      .orientation = ace::math::AroundZ(0.3f) * ace::math::AroundY(1.57079633f),
  };
  constexpr float WIDE = 1000.0f;
  course.AddFlameSpot(scene, shadow, shadow, WIDE);
  REQUIRE(scene.items.size() == before + 1);
  const SceneItem& spot = scene.items.back();
  CHECK(spot.look.blend == Blend::ADD);
  CHECK(spot.look.fog.has_value());
  CHECK(spot.look.tint.blue > spot.look.tint.red);
  // Behind the machine, close to the road, and as the road leans.
  const Vector3 there =
      ToLocal(spot.placement.position - shadow.position, shadow.orientation);
  CHECK(there.z < -20.0f);
  CHECK(there.y < -5.0f);
  CHECK(there.y > -18.0f);
  CHECK(spot.placement.orientation == shadow.orientation);

  // Seen from above it is brightest in its middle, and it has no edge.
  ace::render::PictureRenderer renderer(gpu.Get());
  Scene alone;
  alone.items.push_back(spot);
  alone.items.back().placement.orientation = {};
  alone.items.back().placement.position = {};
  alone.camera = {
      .position = {.y = 1000.0f},
      .orientation = {.up = {.z = 1.0f}, .forward = {.y = -1.0f}},
      .halfHeight = 0.4f,
  };
  const ace::assets::Picture picture = renderer.Draw(alone, 128, 128);
  std::vector<int> across;
  across.reserve(picture.width);
  for (std::size_t x = 0; x < picture.width; ++x) {
    across.push_back(
        picture.pixels.at((picture.height / 2 * picture.width + x) *
                              ace::assets::Picture::BYTES_PER_PIXEL +
                          2));
  }
  const auto brightest = std::ranges::max_element(across);
  CHECK(*brightest > 25);
  CHECK(across.front() == 0);
  CHECK(across.back() == 0);
  CHECK(std::is_sorted(across.begin(), brightest));
  CHECK(std::is_sorted(brightest, across.end(), std::greater()));
  for (std::size_t x = 1; x < across.size(); ++x) {
    CHECK(std::abs(across.at(x) - across.at(x - 1)) <= *brightest / 8);
  }

  // Not without the glow, and not far away, where it fades first.
  const auto spotAt = [&](float away) {
    Scene far = course.MakeScene({}, {}, 0.0f);
    const std::size_t count = far.items.size();
    const Placement place{.position = {.x = away}};
    course.AddFlameSpot(far, place, place, WIDE);
    return far.items.size() == count ? 0.0f : far.items.back().look.tint.blue;
  };
  CHECK(spotAt(2400.0f) == spotAt(500.0f));
  CHECK(spotAt(4000.0f) < spotAt(500.0f));
  CHECK(spotAt(5100.0f) == 0.0f);
  const DrawnCourse plain(gpu.Get(), PavedRing(), models, {}, {},
                          {.glow = false});
  Scene dark = plain.MakeScene({}, {}, 0.0f);
  plain.AddFlameSpot(dark, shadow, shadow, WIDE);
  CHECK(dark.items.size() == before);
}

TEST_CASE("a flame's spot of light stays on the road and leaves in a jump") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const auto spot = [&](float high, float room) -> std::optional<SceneItem> {
    Scene scene = course.MakeScene({}, {}, 0.0f);
    const std::size_t before = scene.items.size();
    course.AddFlameSpot(scene, {.position = {.y = high}}, {}, room);
    return scene.items.size() == before ? std::nullopt
                                        : std::optional(scene.items.back());
  };
  const auto size = [&](float room) {
    return spot(0.0f, room).value_or(SceneItem{}).placement.scale;
  };
  const auto light = [&](float high) {
    return spot(high, 1000.0f)
        .value_or(SceneItem{.look = {.tint = {}}})
        .look.tint.blue;
  };
  // In the middle of a wide road it is round; near a side it ends there.
  CHECK(size(1000.0f).x == size(1000.0f).z);
  CHECK(size(90.0f) == Vector3{.x = 90.0f, .y = 1.0f, .z = size(1000.0f).z});
  CHECK_FALSE(spot(0.0f, 0.0f).has_value());
  // Hardly less light where a machine hovers a little higher, half of it
  // 140 up, and none out of the flame's reach.
  CHECK(light(10.0f) > 0.98f * light(0.0f));
  CHECK(std::abs(light(140.0f) / light(0.0f) - 0.5f) < 0.03f);
  CHECK_FALSE(spot(261.0f, 1000.0f).has_value());
}

TEST_CASE("without the sky, the objects or the lights they are not drawn") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings = {{.position = 1.0f}};
  const std::vector<ace::game::Searchlight> lights{{.position = 1.0f}};
  const auto draw = [&](const ace::game::Detail& detail) {
    const DrawnCourse course(gpu.Get(), ring, models, lights, {}, detail);
    Scene scene = course.MakeScene({}, {}, 0.0f);
    course.AddSearchlights(scene, 0.0f);
    return scene;
  };
  const Scene all = draw({});
  CHECK(CountAt(all, SKY) == 1);
  const Scene dark = draw({.sky = false});
  CHECK(CountAt(dark, SKY) == 0);
  CHECK(dark.background.blue > 0.0f);
  // The ground goes over into that.
  CHECK(dark.items.front().look.fog.value_or(ace::render::Fog{}).color ==
        dark.background);
  CHECK(dark.items.size() == all.items.size() - 1);
  CHECK(draw({.objects = false}).items.size() == all.items.size() - 1);
  CHECK(draw({.lights = false}).items.size() == all.items.size() - 1);
}
