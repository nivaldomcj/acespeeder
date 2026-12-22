#pragma once

#include "assets/extractor/program/Edition.hpp"

#include <cstdint>

// Where the courses' code and data are in AceSpeeder_window.exe, the
// original's and the remix's. Addresses are allowed in the extractor's code,
// which runs those two programs (AGENTS.md).
namespace ace::assets::extractor::course_addresses {

  struct Code {
    // Calls the track function of the stage and course.
    std::uint32_t buildTrack = 0;
    // The part of the race's set-up that calls the scenery function of the
    // stage and course, from its switch to the code after it.
    std::uint32_t placeScenery = 0;
    std::uint32_t sceneryPlaced = 0;
    // These load models, so ours run instead.
    std::uint32_t addGate = 0;
    std::uint32_t addBuilding = 0;
    // The C runtime's floor, and its conversion to a whole number.
    std::uint32_t floor = 0;
    std::uint32_t toInteger = 0;
  };

  constexpr Code CodeOf(Edition edition) {
    if (edition == Edition::REMIX) {
      return {
          .buildTrack = 0x418910,
          .placeScenery = 0x418534,
          .sceneryPlaced = 0x4185D4,
          .addGate = 0x40E650,
          .addBuilding = 0x40E230,
          .floor = 0x42FBA3,
          .toInteger = 0x42FB54,
      };
    }
    return {
        .buildTrack = 0x419310,
        .placeScenery = 0x418C44,
        .sceneryPlaced = 0x418E19,
        .addGate = 0x40E510,
        .addBuilding = 0x40E0F0,
        .floor = 0x440DD3,
        .toInteger = 0x440D84,
    };
  }

  // The addresses below are the original's. The remix's program is shorter,
  // and all its data lies this much lower.
  constexpr std::uint32_t DataLower(Edition edition) {
    return edition == Edition::REMIX ? 0x11000 : 0;
  }

  constexpr std::uint32_t STAGE = 0x45471C;
  constexpr std::uint32_t COURSE = 0x45471E;

  // What the track function fills: arrays with one entry per segment.
  constexpr std::uint32_t LAST_SEGMENT = 0x44F510;
  constexpr std::uint32_t START_X = 0x44F514;
  constexpr std::uint32_t START_Y = 0x44F58C;
  constexpr std::uint32_t START_Z = 0x44F604;
  constexpr std::uint32_t CONTROL_X = 0x44F67C;
  constexpr std::uint32_t CONTROL_Y = 0x44F6F4;
  constexpr std::uint32_t CONTROL_Z = 0x44F76C;
  constexpr std::uint32_t START_BANK = 0x44F7E4;
  constexpr std::uint32_t CONTROL_BANK = 0x44F85C;
  constexpr std::uint32_t START_SECTION_X = 0x44F8D4;
  constexpr std::uint32_t END_SECTION_X = 0x44FC94;
  constexpr std::uint32_t START_SECTION_Y = 0x450054;
  constexpr std::uint32_t END_SECTION_Y = 0x450414;
  constexpr std::uint32_t KIND = 0x4507D4;
  constexpr std::uint32_t SURFACES = 0x450810;
  constexpr std::uint32_t LENGTH = 0x4509F0;
  constexpr std::uint32_t STARTS_DIFFERENT = 0x450A68;
  constexpr std::uint32_t ENDS_DIFFERENT = 0x450AA4;
  constexpr std::uint32_t PLAYER_START = 0x450AE0;
  constexpr std::uint32_t RIVAL_TIME = 0x450AE4;
  constexpr std::uint32_t LAPS = 0x450F24;
  constexpr std::uint32_t BASE_TIME = 0x450F28;
  constexpr std::uint32_t SCENERY_SET = 0x450F30;
  constexpr std::uint32_t MUSIC = 0x450F32;
  constexpr std::uint32_t CAMERA = 0x450F34;

  constexpr std::uint32_t ZONE_COUNT = 0x455258;
  constexpr std::uint32_t ZONE_SEGMENT = 0x45525C;
  constexpr std::uint32_t ZONE_ENDS = 0x45529C;
  constexpr std::uint32_t ZONE_SIDES = 0x45531C;
  constexpr std::uint32_t ZONE_KIND = 0x45539C;
  constexpr std::uint32_t ZONE_FLIGHT_TICKS = 0x4553BC;
  constexpr std::uint32_t ZONE_FLIGHT_CONTROL = 0x4553FC;
  constexpr std::uint32_t ZONE_FLIGHT_LANDING = 0x45563C;

}  // namespace ace::assets::extractor::course_addresses
