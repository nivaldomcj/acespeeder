#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/player/ReplayFile.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>
#include <string_view>
#include <utility>

using ace::assets::DataError;
using ace::assets::ReadReplay;
using ace::assets::WriteReplay;
using ace::game::CarInput;
using ace::game::Replay;

TEST_CASE("a replay is a machine, a time and runs of inputs") {
  // Two ticks of nothing, three with the button and left, one with right.
  const Replay replay = ReadReplay("3\n0.165000\n3\n20\n35\n12\n", "made.dat");
  const CarInput turning{.button = true, .left = true};
  CHECK(replay ==
        Replay{
            .machine = 3,
            .seconds = 0.165,
            .ticks = {{}, {}, turning, turning, turning, {.right = true}},
        });
}

TEST_CASE("a damaged replay says what is wrong with it") {
  using Case = std::pair<std::string_view, std::string_view>;
  const auto [text, why] = GENERATE(
      Case{"8\n1.0\n0\n", "made.dat, line 1: there is no such machine"},
      Case{"1\n1.0\n2\n14\n", "line 4: the file ends too early"},
      Case{"1\n1.0\n-1\n14\n", "line 3: there can't be fewer than 0 runs"},
      Case{"1\n1.0\n1\n14\n20\n", "line 5: there are more runs than"},
      Case{"1\n1.0\n1\n18\n", "line 4: not a run of inputs"},
      Case{"1\n1.0\n1\n-14\n", "line 4: not a run of inputs"},
      Case{"1\n1.0\n1\n2000000004\n", "line 4: the replay is too long"},
      Case{"1\n1.0\n1\n14\nsteering 0\n", "line 5: no car steers like this"},
      Case{"1\n1.0\n1\n14\nsteering 100000\n", "line 5: no car steers like"},
      Case{"1\n1.0\n1\n14\nsteering fast\n", "line 5"},
      Case{"1\n1.0\n1\n14\nsteering\n", "line 5"},
      Case{"1\n1.0\n1\n14\nsteering125\n", "line 5"},
      Case{"1\n1.0\n1\n14\nsteering 90\n14\n", "line 6: there is more"},
      Case{"", "the file ends too early"});
  CHECK_THROWS_WITH(ReadReplay(text, "made.dat"),
                    Catch::Matchers::ContainsSubstring(std::string(why)));
}

TEST_CASE("the shipped replays last as long as they say") {
  const auto files = ace::tests::GameFiles(".dat");
  REQUIRE(files.size() == 36);
  for (const auto& [name, bytes] : files) {
    INFO(name);
    const Replay replay =
        ReadReplay(std::string(bytes.begin(), bytes.end()), name);
    // The tick that crosses the line is not timed.
    const auto timed = static_cast<double>(replay.ticks.size() - 1);
    CHECK_THAT(replay.seconds, Catch::Matchers::WithinAbs(timed * 0.033, 1e-4));
    // Written again, it is the same file.
    CHECK(WriteReplay(replay) == std::string(bytes.begin(), bytes.end()));
  }
}

TEST_CASE("a replay reads back as it was written") {
  const CarInput all{.button = true, .left = true, .right = true};
  const Replay replay{
      .machine = 7,
      .seconds = 0.132,
      .ticks = {{.left = true}, {.right = true}, {.right = true}, all, {}},
  };
  CHECK(WriteReplay(replay) == "7\n0.132000\n4\n11\n22\n17\n10\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
  CHECK(WriteReplay({}) == "0\n0.000000\n0\n");
  CHECK(ReadReplay(WriteReplay({}), "made.dat") == Replay{});
}

TEST_CASE("a replay says how the machine steered, if not as the original's") {
  Replay replay{
      .machine = 4,
      .seconds = 0.033,
      .steeringPercent = 125,
      .ticks = {{.left = true}, {.left = true}},
  };
  // After the runs, where the original no longer reads.
  CHECK(WriteReplay(replay) == "4\n0.033000\n1\n21\nsteering 125\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
  // The original's own, and ours from before, say nothing.
  replay.steeringPercent = ace::game::ORIGINAL_STEERING;
  CHECK(WriteReplay(replay) == "4\n0.033000\n1\n21\n");
  CHECK(ReadReplay("4\n0.033000\n1\n21\n", "made.dat") == replay);
}

TEST_CASE("a run too long for the original is split") {
  Replay replay;
  replay.ticks.assign(7000, {.button = true});
  // 3276 at most: times 10 and the code, it must fit in 16 bits.
  CHECK(WriteReplay(replay) == "0\n0.000000\n3\n32764\n32764\n4484\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
}
