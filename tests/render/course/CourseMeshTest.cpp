#include "Differences.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/ByteReader.hpp"
#include "game/MadeCourse.hpp"
#include "render/course/CourseMesh.hpp"
#include "render/course/HeightsOver.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

using ace::assets::ByteReader;
using ace::game::Course;
using ace::game::RoadKind;
using ace::math::Vector3;
using ace::render::BuildRoad;
using ace::render::Color;
using ace::render::RoadPiece;
using ace::render::TintedStretch;
using ace::render::Vertex;
using ace::tests::Worst;

namespace {

  // A course that is a trough with floor and walls, with open ends at the
  // second segment.
  Course MadeRoad() {
    Course course = ace::tests::RingCourse();
    for (auto& segment : course.segments) {
      segment.surfaces = {0, 1, 7, 9, 7, 1, 0, 0};
      segment.length = 4;
    }
    course.segments.at(1).startsDifferent = true;
    course.segments.at(1).endsDifferent = true;
    return course;
  }

  // The way a triangle faces.
  Vector3 Front(const std::vector<Vertex>& corners, std::size_t triangle) {
    const Vector3& a = corners.at(3 * triangle).position;
    return Normalized(Cross(corners.at(3 * triangle + 1).position - a,
                            corners.at(3 * triangle + 2).position - a));
  }

  float Largest(const Vector3& a) {
    return Worst({std::abs(a.x), std::abs(a.y), std::abs(a.z)});
  }

  // Whether every corner's normal is one unit long and points out of the
  // side that its triangle shows, or nearly, where the road twists.
  void CheckNormals(const Course& course) {
    float length = 0.0f;
    float least = 1.0f;
    for (const RoadPiece& piece : BuildRoad(course)) {
      for (const auto* corners : {&piece.textured, &piece.plain}) {
        for (std::size_t i = 0; i < corners->size(); ++i) {
          const Vector3& normal = corners->at(i).normal;
          length = Worst({length, std::abs(Length(normal) - 1.0f)});
          const Vector3 front = Front(*corners, i / 3);
          // A lane can be so narrow that it doesn't show.
          if (!std::isnan(front.x)) {
            least = std::min(least, Dot(normal, front));
          }
        }
      }
    }
    CHECK(length < 1.0e-5f);
    CHECK(least > 0.9f);
  }

  // The made tunnel has no ceiling. This one goes on from its right wall over
  // to the left one.
  void AddCeiling(Course& course) {
    for (auto& segment : course.segments) {
      for (auto* section : {&segment.startSection, &segment.endSection}) {
        section->x.at(6) = section->x.at(7) = section->x.at(2);
      }
    }
  }

  // How far the normals of two segments are apart, at worst, where the road
  // goes on from one to the next without an open end.
  float WorstJoint(const Course& course) {
    constexpr std::size_t CORNERS_OF_ROW = 6;
    const std::vector<RoadPiece> pieces = BuildRoad(course);
    float worst = 0.0f;
    for (std::size_t i = 0; i + 1 < pieces.size(); ++i) {
      const auto& segment = course.segments.at(i);
      if (segment.endsDifferent) {
        continue;
      }
      const auto cornersOf = [&](std::size_t piece) {
        return CORNERS_OF_ROW *
               static_cast<std::size_t>(course.segments.at(piece).length);
      };
      const std::vector<Vertex>& before = pieces.at(i).textured;
      const std::vector<Vertex>& after = pieces.at(i + 1).textured;
      // The lanes one after the other, up to the end of the one and from the
      // start of the other.
      const auto lanes = static_cast<std::size_t>(std::ranges::count_if(
          segment.surfaces | std::views::take(segment.surfaces.size() - 1),
          [](int surface) { return surface != 0; }));
      for (std::size_t lane = 0; lane < lanes; ++lane) {
        const std::size_t end =
            before.size() - (lanes - lane - 1) * cornersOf(i) - CORNERS_OF_ROW;
        const std::size_t start = lane * cornersOf(i + 1);
        // The left corners, then the right ones.
        for (const auto& [far, near] : {std::pair{1, 0}, std::pair{3, 2}}) {
          const Vertex& last = before.at(end + static_cast<std::size_t>(far));
          const Vertex& first =
              after.at(start + static_cast<std::size_t>(near));
          REQUIRE(Length(last.position - first.position) < 1.0f);
          worst = Worst({worst, Length(last.normal - first.normal)});
        }
      }
    }
    return worst;
  }

  // How far a road is from the original's, at worst.
  struct Differences {
    float position = 0.0f;
    float tunnelPosition = 0.0f;
    float texture = 0.0f;
    float color = 0.0f;
    float endColor = 0.0f;
    std::size_t triangles = 0;
  };

  void Compare(const std::vector<Vertex>& corners, std::size_t count,
               ByteReader& file, bool textured, bool tunnel,
               Differences& worst) {
    float& farthest = tunnel ? worst.tunnelPosition : worst.position;
    // A tunnel's mouths close its ends and have a texture.
    float& most = textured && !tunnel ? worst.color : worst.endColor;
    const auto next = [&] { return std::bit_cast<float>(file.ReadU32()); };
    for (std::size_t i = 0; i < count; ++i) {
      ++worst.triangles;
      const auto corner = [&](std::size_t at) -> const Vertex& {
        return corners.at(3 * i + at);
      };
      for (std::size_t at = 0; at < 3; ++at) {
        const float x = next();
        const float y = next();
        const float z = next();
        const Vector3 wanted{.x = x, .y = y, .z = z};
        farthest = Worst({
            farthest,
            Largest(corner(at).position - wanted),
        });
      }
      for (std::size_t at = 0; at < 3; ++at) {
        const float u = next();
        const float v = next();
        if (textured) {
          worst.texture = Worst({
              worst.texture,
              std::abs(corner(at).u - u),
              std::abs(corner(at).v - v),
          });
        }
      }
      const float red = next();
      const float green = next();
      const float blue = next();
      const Color& color = corner(0).color;
      most = Worst({
          most,
          std::abs(color.red - red),
          std::abs(color.green - green),
          std::abs(color.blue - blue),
      });
    }
  }

  // Compares all 36 courses with the meshes the original built in a CPU
  // emulator (analysis/phase2/tracer/course_mesh.py).
  Differences CompareAll(std::string_view reference,
                         const std::vector<TintedStretch>& tinted) {
    const std::vector<std::uint8_t> bytes = ace::tests::LocalFile(reference);
    ByteReader file(bytes, reference);
    Differences worst;
    for (const Course& course : ace::tests::PlayerCourses()) {
      const std::vector<RoadPiece> pieces = BuildRoad(course, tinted);
      REQUIRE(file.ReadU32() == pieces.size());
      for (std::size_t i = 0; i < pieces.size(); ++i) {
        const RoadPiece& piece = pieces.at(i);
        const bool tunnel =
            course.segments.at(i).kind == ace::game::RoadKind::TUNNEL;
        const std::size_t textured = file.ReadU32();
        const std::size_t plain = file.ReadU32();
        REQUIRE(piece.textured.size() == 3 * textured);
        REQUIRE(piece.plain.size() == 3 * plain);
        Compare(piece.textured, textured, file, true, tunnel, worst);
        Compare(piece.plain, plain, file, false, tunnel, worst);
      }
    }
    CHECK(file.Position() == bytes.size());
    return worst;
  }

}  // namespace

TEST_CASE("a road has rows of two triangles in every lane") {
  const Course course = MadeRoad();
  const std::vector<RoadPiece> pieces = BuildRoad(course);
  REQUIRE(pieces.size() == 4);
  for (const RoadPiece& piece : pieces) {
    // 5 lanes of 4 rows.
    CHECK(piece.textured.size() == std::size_t{5} * 4 * 2 * 3);
  }
  // The floor is the third lane. It looks up and its first row starts where
  // the segment does.
  const std::vector<Vertex>& flat = pieces.at(1).textured;
  constexpr std::size_t FLOOR = std::size_t{2} * 4 * 2;
  CHECK(Length(Front(flat, FLOOR) - Vector3{.y = 1.0f}) < 0.001f);
  CHECK(Length(Front(flat, FLOOR + 1) - Vector3{.y = 1.0f}) < 0.001f);
  CHECK(Length(flat.at(3 * FLOOR).position - Vector3{.y = 0.0f, .z = 1150.0f}) <
        0.001f);
  // Large cell 9, the lower left quarter of the picture.
  CHECK(std::abs(flat.at(3 * FLOOR).u - 0.0025f) < 1.0e-6f);
  CHECK(std::abs(flat.at(3 * FLOOR).v - 0.5025f) < 1.0e-6f);
  CHECK(std::abs(flat.at(3 * FLOOR + 1).v - 0.9975f) < 1.0e-6f);
}

TEST_CASE("open ends are closed with dark faces that look outwards") {
  const std::vector<RoadPiece> pieces = BuildRoad(MadeRoad());
  CHECK(pieces.at(0).plain.empty());
  const std::vector<Vertex>& plain = pieces.at(1).plain;
  REQUIRE(plain.size() == std::size_t{2} * 6 * 3);
  // The second segment starts along +x and ends along -z.
  CHECK(Length(Front(plain, 2) - Vector3{.x = -1.0f}) < 0.001f);
  CHECK(Length(Front(plain, 8) - Vector3{.z = -1.0f}) < 0.001f);
  CHECK(plain.front().color.red < 0.41f);
}

TEST_CASE("a tinted stretch colors the road the most in its middle") {
  const Course course = MadeRoad();
  const std::vector<TintedStretch> tinted{
      {.begin = 1.0f, .end = 2.0f, .change = {.x = 1.0f, .z = -0.5f}},
  };
  const std::vector<RoadPiece> plain = BuildRoad(course);
  const std::vector<RoadPiece> pieces = BuildRoad(course, tinted);
  const auto change = [&](std::size_t segment, std::size_t row) {
    const std::size_t corner = row * 2 * 3;
    const Color& before = plain.at(segment).textured.at(corner).color;
    const Color& after = pieces.at(segment).textured.at(corner).color;
    CHECK(after.green == before.green);
    CHECK(std::abs((after.blue - before.blue) * -2.0f -
                   (after.red - before.red)) < 1.0e-6f);
    return after.red - before.red;
  };
  CHECK(change(0, 3) == 0.0f);
  // The middles of the rows are 1/8 and 3/8 along.
  CHECK(std::abs(change(1, 0) - 0.05f) < 1.0e-6f);
  CHECK(std::abs(change(1, 1) - 0.15f) < 1.0e-6f);
  CHECK(std::abs(change(1, 2) - 0.15f) < 1.0e-6f);
  CHECK(change(2, 0) == 0.0f);
}

TEST_CASE("a road's corners say which way each lane faces") {
  const auto normalOf = [](RoadKind kind, std::size_t lane) {
    Course course = ace::tests::StraightCourse(kind);
    if (kind == RoadKind::TUNNEL) {
      AddCeiling(course);
    }
    const std::vector<RoadPiece> pieces = BuildRoad(course);
    // 50 rows a lane, on a level road that runs along z.
    return pieces.at(1).textured.at(lane * 50 * 2 * 3).normal;
  };
  const auto isNear = [](const Vector3& a, const Vector3& b) {
    return Length(a - b) < 0.001f;
  };
  CHECK(isNear(normalOf(RoadKind::HIGH_WALLS, 3), {.y = 1.0f}));
  // Its walls are 50 wide and 100 high, and look at the road from above.
  CHECK(
      isNear(normalOf(RoadKind::HIGH_WALLS, 2), {.x = 0.8944f, .y = 0.4472f}));
  CHECK(
      isNear(normalOf(RoadKind::HIGH_WALLS, 4), {.x = -0.8944f, .y = 0.4472f}));
  // From inside a tunnel.
  CHECK(isNear(normalOf(RoadKind::TUNNEL, 2), {.x = 1.0f}));
  CHECK(isNear(normalOf(RoadKind::TUNNEL, 4), {.x = -1.0f}));
  CHECK(isNear(normalOf(RoadKind::TUNNEL, 5), {.y = -1.0f}));
}

TEST_CASE("every kind of road points out of the side that shows") {
  for (const RoadKind kind : {
           RoadKind::LOW_WALLS,
           RoadKind::SLAB,
           RoadKind::RAILS,
           RoadKind::TUNNEL,
           RoadKind::KERBS,
           RoadKind::HIGH_WALLS,
       }) {
    // It climbs, leans and has all its ends open.
    Course course = ace::tests::RingCourse();
    for (auto& segment : course.segments) {
      ace::tests::SetKind(segment, kind);
      segment.startsDifferent = true;
      segment.endsDifferent = true;
    }
    if (kind == RoadKind::TUNNEL) {
      AddCeiling(course);
    }
    INFO("kind " << static_cast<int>(kind));
    CheckNormals(course);
  }
}

TEST_CASE("the game's 36 roads point out of the side that shows") {
  float step = 0.0f;
  for (const Course& course : ace::tests::PlayerCourses()) {
    CheckNormals(course);
    step = Worst({step, WorstJoint(course)});
  }
  // From one segment to the next too: no edge shows in the light there.
  CHECK(step < 0.01f);
}

TEST_CASE("the game's 36 roads are the ones the original builds") {
  const Differences plain =
      CompareAll("analysis/phase2/courses/road_mesh.bin", {});
  INFO("position " << plain.position << ", tunnels " << plain.tunnelPosition
                   << ", texture " << plain.texture << ", color "
                   << plain.color);
  CHECK(plain.triangles == 77'386);
  CHECK(plain.position < 0.02f);
  // The mouths of the tunnels differ a little: the original's quarter turns
  // are slightly short, which leaves gaps at the corners, and ours aren't.
  CHECK(plain.tunnelPosition < 1.5f);
  CHECK(plain.texture < 1.0e-5f);
  CHECK(plain.color < 1.0e-5f);
  CHECK(plain.endColor < 1.0e-5f);

  const Differences tinted =
      CompareAll("analysis/phase2/courses/road_mesh_tinted.bin",
                 {
                     {
                         .begin = 1.0f,
                         .end = 2.5f,
                         .change = {.x = 1.0f, .y = -0.5f, .z = -0.5f},
                     },
                 });
  // Not the closing faces: the original tints the one at a segment's start
  // as if it stood at the segment's end.
  CHECK(tinted.color < 1.0e-5f);
}

namespace {

  // How far the drawn floor is from the one the game drives on, at worst.
  float WorstHeight(Course course, float farthest) {
    // Without the walls and the tunnels' mouths, which are not on it.
    for (auto& segment : course.segments) {
      segment.kind = RoadKind::LOW_WALLS;
      for (std::size_t lane = 0; lane < segment.surfaces.size(); ++lane) {
        if (lane != std::size_t{ace::game::ROAD_LANE}) {
          segment.surfaces.at(lane) = 0;
        }
      }
    }
    const std::vector<RoadPiece> pieces = BuildRoad(course, {}, farthest);
    float worst = 0.0f;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
      if (course.segments.at(i).surfaces.at(ace::game::ROAD_LANE) == 0) {
        continue;
      }
      for (const float height : ace::tests::HeightsOver(
               course,
               {.segment = static_cast<int>(i), .end = 1.0f, .right = 1.0f},
               pieces.at(i).textured)) {
        worst = Worst({worst, std::abs(height)});
      }
    }
    return worst;
  }

}  // namespace

TEST_CASE("a road can keep close to the curve the game drives on") {
  const Course bend = ace::tests::BankedBend();
  // A machine that is drawn 6 over the road would be in it.
  CHECK(WorstHeight(bend, ace::render::ANY_DISTANCE) > 8.0f);
  CHECK(WorstHeight(bend, 1.0f) < 1.3f);
}

TEST_CASE("a road that keeps close has the original's rows, only divided") {
  constexpr std::size_t LANES = 5;
  constexpr std::size_t QUAD = 6;
  const Course bend = ace::tests::BankedBend();
  const std::vector<RoadPiece> rough = BuildRoad(bend);
  const std::vector<RoadPiece> close = BuildRoad(bend, {}, 1.0f);
  REQUIRE(close.size() == rough.size());
  for (std::size_t i = 0; i < rough.size(); ++i) {
    const std::vector<Vertex>& all = close.at(i).textured;
    CHECK(close.at(i).plain == rough.at(i).plain);
    // Every corner is still there, with its texture and its color.
    CHECK(std::ranges::all_of(rough.at(i).textured, [&](const Vertex& corner) {
      return std::ranges::find(all, corner) != all.end();
    }));
    REQUIRE(all.size() % (LANES * QUAD) == 0);
    const std::size_t lane = all.size() / LANES;
    const std::size_t roughLane = rough.at(i).textured.size() / LANES;
    float unevenness = 0.0f;
    for (std::size_t quad = 0; quad < all.size(); quad += QUAD) {
      const Vertex& nearLeft = all.at(quad);
      const Vertex& farLeft = all.at(quad + 1);
      const Vertex& nearRight = all.at(quad + 2);
      const Vertex& farRight = all.at(quad + 3);
      // No gap to the next lane.
      if (quad + lane < all.size()) {
        CHECK(nearRight.position == all.at(quad + lane).position);
        CHECK(farRight.position == all.at(quad + lane + 1).position);
      }
      // Nor to the next part, of this row or the next one. The texture goes on
      // too, but from row to row, where it starts again.
      if ((quad + QUAD) % lane != 0) {
        const Vertex& next = all.at(quad + QUAD);
        CHECK(farLeft.position == next.position);
        CHECK(farLeft.normal == next.normal);
        const bool isNewRow =
            farLeft.v == rough.at(i).textured.at(quad / lane * roughLane + 1).v;
        if (!isNewRow) {
          CHECK(farLeft.v == next.v);
          CHECK(farLeft.color == next.color);
          // As much of the texture on each part.
          const float now = farLeft.v - nearLeft.v;
          const float then = all.at(quad + QUAD + 1).v - next.v;
          unevenness = Worst({unevenness, std::abs(now - then)});
        }
      }
      CHECK(farLeft.v == farRight.v);
      CHECK(nearLeft.v == nearRight.v);
    }
    CHECK(unevenness < 1.0e-6f);
  }
  CHECK(close.front().textured.size() > 2 * rough.front().textured.size());

  // A road without a bend has nothing to divide.
  Course straight = ace::tests::StraightCourse();
  for (auto& segment : straight.segments) {
    segment.surfaces.at(ace::game::ROAD_LANE) = 9;
  }
  const std::vector<RoadPiece> plain = BuildRoad(straight);
  const std::vector<RoadPiece> same = BuildRoad(straight, {}, 1.0f);
  for (std::size_t i = 0; i < plain.size(); ++i) {
    CHECK(same.at(i).textured == plain.at(i).textured);
  }
}

namespace {

  void CheckRoadsKeepClose(const std::vector<Course>& courses) {
    float rough = 0.0f;
    float close = 0.0f;
    for (const Course& course : courses) {
      rough = Worst({rough, WorstHeight(course, ace::render::ANY_DISTANCE)});
      close = Worst({close, WorstHeight(course, 1.0f)});
    }
    CAPTURE(rough, close);
    // The original's machines float 20 over the road.
    CHECK(rough > 20.0f);
    CHECK(rough < 32.0f);
    CHECK(close < 1.5f);
  }

}  // namespace

TEST_CASE("the game's 36 roads can keep close to the curves it drives on") {
  CheckRoadsKeepClose(ace::tests::PlayerCourses());
}

TEST_CASE("the remix's 12 roads can keep close to the curves it drives on") {
  CheckRoadsKeepClose(ace::tests::RemixCourses());
}
