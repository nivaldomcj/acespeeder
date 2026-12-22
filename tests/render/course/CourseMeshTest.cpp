#include "Differences.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/ByteReader.hpp"
#include "game/MadeCourse.hpp"
#include "render/course/CourseMesh.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

using ace::assets::ByteReader;
using ace::game::Course;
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

  // Half way along, and a quarter circle's chord away from its ends.
  CHECK(Length(pieces.at(1).reach.middle - Vector3{.x = 750.0f, .z = 750.0f}) <
        0.001f);
  CHECK(std::abs(pieces.at(1).reach.radius - std::hypot(750.0f, 250.0f)) <
        0.001f);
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
