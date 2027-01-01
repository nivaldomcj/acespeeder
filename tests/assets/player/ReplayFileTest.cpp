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
using ace::game::MachineStrength;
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
      Case{"1\n1.0\n1\n54\nbrakes 1\n", "line 5: ticks without the brake"},
      Case{"1\n1.0\n1\n54\nbrakes\n", "line 5: there are more runs"},
      Case{"1\n1.0\n1\n54\nbrakes 1 2 1\n", "line 5: ticks without the"},
      Case{"1\n1.0\n1\n54\nbrakes 1 -2\n", "line 5: not a run of the brake"},
      Case{"1\n1.0\n1\n54\nbrakes 1 0\n", "line 5: not a run of the brake"},
      Case{"1\n1.0\n1\n54\nbrakes 3 3\n", "line 5: not a run of the brake"},
      Case{"1\n1.0\n1\n54\nbrakes 1 2147483647\n", "line 5: not a run of"},
      Case{"1\n1.0\n1\n54\nbrakes 1 two\n", "line 5"},
      Case{"1\n1.0\n1\n54\nbrakes1 2\n", "line 5"},
      Case{"1\n1.0\n1\n54\nbrakes 1 2\nbrakes 1 2\n", "line 6: there is"},
      Case{"1\n1.0\n1\n54\nbrakes 1 2\nsteering 90\n", "line 6: there is"},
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

TEST_CASE("a replay says how strong the machine was, if not the original's") {
  Replay replay{
      .machine = 4,
      .seconds = 0.033,
      .strength = MachineStrength{.topThrust = 2.8f, .boost = 10, .jump = 3.5f},
      .ticks = {{.left = true}, {.left = true}},
  };
  CHECK(WriteReplay(replay) == "4\n0.033000\n1\n21\nstrength 2.8 10 3.5\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
  // Between the other two lines.
  replay.steeringPercent = 125;
  replay.ticks.front().brake = true;
  CHECK(WriteReplay(replay) ==
        "4\n0.033000\n1\n21\nsteering 125\nstrength 2.8 10 3.5\n"
        "brakes 0 1\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
}

TEST_CASE("a replay of a machine that can't be is refused") {
  const std::string line = GENERATE(
      "strength", "strength ", "strength 2.8 10", "strength 2.8 10 5 1",
      "strength2.8 10 5", "strength 0 10 5", "strength -1 10 5",
      "strength 11 10 5", "strength 2.8 -1 5", "strength 2.8 101 5",
      "strength 2.8 10 -1", "strength 2.8 10 101", "strength nan 10 5",
      "strength 2.8 nan 5", "strength 2.8 10 inf", "strength a b c",
      "strength 2.8 10 5\nstrength 2.8 10 5",
      "strength 2.8 10 5\nsteering 125");
  CAPTURE(line);
  CHECK_THROWS(ReadReplay("4\n0.033000\n1\n21\n" + line + "\n", "made.dat"));
}

TEST_CASE("a replay says when the machine braked, if it did") {
  const CarInput pushing{.button = true};
  const CarInput both{.button = true, .brake = true};
  const CarInput braking{.left = true, .brake = true};
  Replay replay{
      .machine = 4,
      .seconds = 0.198,
      .ticks = {pushing, both, both, braking, pushing, both, pushing},
  };
  // In turn, how many ticks without the brake and how many with it. The runs
  // before it stay as the original knows them.
  constexpr std::string_view RUNS = "4\n0.198000\n3\n34\n11\n34\n";
  CHECK(WriteReplay(replay) == std::string(RUNS) + "brakes 1 3 1 1\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
  replay.steeringPercent = 75;
  CHECK(WriteReplay(replay) ==
        std::string(RUNS) + "steering 75\nbrakes 1 3 1 1\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
  // By hand, with more space than it needs.
  CHECK(ReadReplay(std::string(RUNS) + "steering  75\nbrakes  1 3\t1  1 \n",
                   "made.dat") == replay);
  // From the first tick to the last.
  replay.ticks.assign(5, both);
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
}

TEST_CASE("a run too long for the original is split") {
  Replay replay;
  replay.ticks.assign(7000, {.button = true});
  // 3276 at most: times 10 and the code, it must fit in 16 bits.
  CHECK(WriteReplay(replay) == "0\n0.000000\n3\n32764\n32764\n4484\n");
  CHECK(ReadReplay(WriteReplay(replay), "made.dat") == replay);
}
