#include "game/course/CourseDressing.hpp"

#include <array>
#include <cstddef>

namespace ace::game {

  namespace {

    // The places the original counts: one fewer than our segments, the last
    // of which only closes the loop.
    int PointsOf(const Course& course) {
      return static_cast<int>(course.segments.size()) - 2;
    }

    // A quarter of the time a stretch starts where the last step ended,
    // 0.7 to 1.2 segments long; then the next step, up to 0.3 on. Original:
    // 0x40b340.
    std::vector<TintedStretch> Tint(const Course& course, Random& random) {
      constexpr float FIRST = 0.5f;
      constexpr double CHANCE = 0.25;
      constexpr double SHORTEST = 0.7;
      constexpr double LONGER = 0.5;
      constexpr double STEP = 0.3;
      constexpr std::array<math::Vector3, 6> CHANGES{
          {
              {.x = 1.0f, .y = -0.5f, .z = -0.5f},
              {.x = -0.5f, .y = 1.0f, .z = -0.5f},
              {.x = -0.5f, .y = -0.5f, .z = 1.0f},
              {.x = -1.0f, .y = 0.5f, .z = 0.5f},
              {.x = 0.5f, .y = -1.0f, .z = 0.5f},
              {.x = 0.5f, .y = 0.5f, .z = -1.0f},
          },
      };
      const double last = PointsOf(course) + 0.5;
      std::vector<TintedStretch> tinted;
      float at = FIRST;
      while (true) {
        if (random.Fraction() < CHANCE) {
          const float begin = at;
          // The original goes on from the end, rounded, but stops on the
          // end not rounded.
          const double end = random.Fraction() * LONGER + at + SHORTEST;
          at = static_cast<float>(end);
          if (last < end) {
            return tinted;
          }
          const auto change = CHANGES.at(static_cast<std::size_t>(
              random.Below(static_cast<int>(CHANGES.size()))));
          tinted.push_back({.begin = begin, .end = at, .change = change});
        }
        const double next = random.Fraction() * STEP + at;
        at = static_cast<float>(next);
        if (last < next) {
          return tinted;
        }
      }
    }

    // Original: 0x41f490 and 0x41f310.
    std::vector<Searchlight> PlaceSearchlights(const Course& course,
                                               Random& random) {
      constexpr double NEAREST = 1500.0;
      constexpr double SPREAD = 3500.0;
      constexpr double FULL_TURN = 6.28;
      constexpr double LONGEST_PHASE = 1000.0;
      const int points = PointsOf(course);
      std::vector<Searchlight> searchlights;
      for (int i = 0; i < points; ++i) {
        const double along = random.Fraction();
        const double sideways = random.Fraction() >= 0.5
                                    ? -NEAREST - random.Fraction() * SPREAD
                                    : random.Fraction() * SPREAD + NEAREST;
        const double turn = random.Fraction() * FULL_TURN;
        searchlights.push_back({
            .position = static_cast<float>(along * (points + 1)),
            .sideways = static_cast<float>(sideways),
            .turn = static_cast<float>(turn),
            .phase = static_cast<float>(random.Fraction() * LONGEST_PHASE),
        });
      }
      return searchlights;
    }

  }  // namespace

  void CourseDressing::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(tinted.size());
    for (const TintedStretch& stretch : tinted) {
      fingerprint.Add(stretch.begin);
      fingerprint.Add(stretch.end);
      fingerprint.Add(stretch.change);
    }
    fingerprint.Add(searchlights.size());
    for (const Searchlight& light : searchlights) {
      fingerprint.Add(light.position);
      fingerprint.Add(light.sideways);
      fingerprint.Add(light.turn);
      fingerprint.Add(light.phase);
    }
  }

  CourseDressing DressCourse(const Course& course, Random& random) {
    CourseDressing dressing;
    dressing.tinted = Tint(course, random);
    dressing.searchlights = PlaceSearchlights(course, random);
    return dressing;
  }

}  // namespace ace::game
