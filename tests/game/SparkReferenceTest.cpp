// Where the player's machine throws its sparks, next to the original's, whose
// own code ran in an emulator (analysis/phase2/tracer/sounds.py writes the
// file and says how).
#include "game/OriginalCars.hpp"
#include "game/ShippedRaces.hpp"
#include "game/race/Particles.hpp"
#include "game/screens/RaceScreen.hpp"
#include "math/space/Vector3.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

using ace::game::RaceScreen;
using ace::math::Vector3;

namespace {

  // What threw a spark of the original's. Original: a side wall's at
  // 0x405aee, 0x405d87, 0x40661c and 0x4068b9 in Car_Update, a bump's at
  // 0x407260.
  enum class Kind : std::uint8_t { WALL = 1, BUMP = 2, OTHER = 3 };

  // One spark of the original's: what threw it, and where it starts, in the
  // machine's own directions.
  struct Thrown {
    Kind kind = Kind::OTHER;
    Vector3 from;
  };

  std::vector<Thrown> ReadTick(ace::tests::OriginalFile& file) {
    std::vector<Thrown> thrown(static_cast<std::size_t>(file.Int()));
    for (Thrown& spark : thrown) {
      spark.kind = static_cast<Kind>(file.Int());
      spark.from.x = file.Float();
      spark.from.y = file.Float();
      spark.from.z = file.Float();
    }
    return thrown;
  }

  // Ours that were thrown in the last tick, which has already moved them
  // once: where they started.
  std::vector<Vector3> JustThrown(const RaceScreen& race) {
    std::vector<Vector3> thrown;
    for (const ace::game::Particle& spark : race.SparksOff().Flying()) {
      if (spark.age == 1) {
        thrown.push_back(spark.before);
      }
    }
    return thrown;
  }

  struct Count {
    int wallSparks = 0;
    int bumpSparks = 0;
  };

  void Compare(const RaceScreen& race, const std::vector<Thrown>& theirs,
               Count& count) {
    // A bump's are worked out in another order than the original's.
    constexpr float NEAR_BUMP = 1e-5f;
    std::vector<Vector3> ours = JustThrown(race);
    REQUIRE(ours.size() == theirs.size());
    for (const Thrown& spark : theirs) {
      CAPTURE(static_cast<int>(spark.kind), spark.from.x, spark.from.y,
              spark.from.z);
      const bool isBump = spark.kind == Kind::BUMP;
      const auto same = std::ranges::find_if(ours, [&](const Vector3& from) {
        return isBump ? ace::math::Length(from - spark.from) < NEAR_BUMP
                      : from == spark.from;
      });
      REQUIRE(same != ours.end());
      ours.erase(same);
      ++(isBump ? count.bumpSparks : count.wallSparks);
    }
  }

}  // namespace

TEST_CASE("the player's machine throws its sparks where the original's does") {
  ace::tests::OriginalFile file("sparks.bin");
  Count count;
  const int races = ace::tests::PlayShippedRaces(
      file, [&count](const RaceScreen& race, ace::tests::OriginalFile& ticks) {
        Compare(race, ReadTick(ticks), count);
      });
  CHECK(races == ace::game::COURSES);
  // All of them were seen: 2,252 sparks of 563 wall hits, 420 of 84 bumps.
  CHECK(count.wallSparks > 2000);
  CHECK(count.bumpSparks > 400);
}
