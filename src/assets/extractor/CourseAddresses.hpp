#pragma once

#include <cstdint>

// Where the courses' code and data are in AceSpeeder_window.exe. Addresses
// are allowed in the extractor's code, which runs that one program
// (AGENTS.md).
namespace ace::assets::extractor::course_addresses {

  constexpr std::uint32_t STAGE = 0x45471C;
  constexpr std::uint32_t COURSE = 0x45471E;
  // Calls the track function of the stage and course.
  constexpr std::uint32_t BUILD_TRACK = 0x419310;
  // The part of the race's set-up that calls the scenery function of the
  // stage and course, from its switch to the code after it.
  constexpr std::uint32_t PLACE_SCENERY = 0x418C44;
  constexpr std::uint32_t SCENERY_PLACED = 0x418E19;
  // These load models, so ours run instead.
  constexpr std::uint32_t ADD_GATE = 0x40E510;
  constexpr std::uint32_t ADD_BUILDING = 0x40E0F0;
  // The C runtime's floor, and its conversion to a whole number.
  constexpr std::uint32_t FLOOR = 0x440DD3;
  constexpr std::uint32_t TO_INTEGER = 0x440D84;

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
