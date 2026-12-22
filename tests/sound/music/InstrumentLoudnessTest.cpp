#include "sound/music/InstrumentLoudness.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::sound::DrumCorrection;
using ace::sound::InstrumentCorrection;

TEST_CASE("only what the songs use is corrected") {
  // The open hi-hat of two kits, and a kit and a drum of no song.
  CHECK(DrumCorrection(0, 46) > 3.0f);
  CHECK(DrumCorrection(24, 46) < 2.0f);
  CHECK(DrumCorrection(8, 46) == 0.0f);
  CHECK(DrumCorrection(0, 13) == 0.0f);
  // The music box, and a piano of no song.
  CHECK(InstrumentCorrection(10) > 5.0f);
  CHECK(InstrumentCorrection(1) == 0.0f);
}
