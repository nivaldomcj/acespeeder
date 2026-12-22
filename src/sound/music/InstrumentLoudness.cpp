#include "sound/music/InstrumentLoudness.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <utility>

namespace ace::sound {

  namespace {

    // An instrument's program or a drum's key, and its decibels.
    using Correction = std::pair<int, float>;

    // What the game's songs use. Measured from a recording of Windows XP's
    // synthesizer playing each part of each song alone, less what keeps the
    // songs as loud as they were next to the effects. Another version of the
    // bank needs its own numbers (docs/dev.md).
    constexpr auto INSTRUMENTS = std::to_array<Correction>({
        {0, -2.3f},   {2, 2.7f},    {7, -0.5f},  {10, 6.2f},  {19, 1.5f},
        {27, -1.2f},  {29, -0.2f},  {33, -4.2f}, {34, -0.4f}, {35, -5.8f},
        {36, -6.4f},  {38, -3.0f},  {40, 4.3f},  {41, 6.6f},  {42, 4.0f},
        {43, 5.0f},   {50, 2.4f},   {57, -0.8f}, {58, 2.0f},  {65, -1.9f},
        {68, 2.6f},   {80, 0.3f},   {81, 3.3f},  {86, 1.7f},  {87, 3.3f},
        {89, 0.3f},   {90, 0.9f},   {91, 3.3f},  {96, 6.1f},  {104, 1.0f},
        {113, -0.6f}, {116, -3.5f},
    });
    constexpr auto STANDARD_KIT = std::to_array<Correction>({
        {34, 1.0f}, {35, -1.3f}, {36, -1.2f}, {38, -1.5f}, {39, 0.8f},
        {40, 0.8f}, {42, 1.8f},  {43, -2.9f}, {44, 0.8f},  {45, -3.8f},
        {46, 4.6f}, {47, -5.5f}, {48, -7.8f}, {49, -0.5f}, {50, -4.7f},
        {51, 3.7f}, {52, 4.0f},  {54, -1.8f}, {55, -2.5f}, {57, -0.8f},
        {59, 3.7f},
    });
    constexpr auto POWER_KIT = std::to_array<Correction>({
        {31, 2.1f},
        {36, -2.3f},
        {42, 0.4f},
        {43, -7.3f},
        {45, -7.3f},
        {46, 4.0f},
        {47, -6.8f},
        {49, 1.0f},
        {50, -6.4f},
        {51, 3.8f},
    });
    constexpr auto ELECTRONIC_KIT = std::to_array<Correction>({
        {42, 1.7f},
        {46, 1.2f},
        {49, 0.6f},
        {51, 3.0f},
        {57, -0.4f},
    });
    constexpr auto ANALOG_KIT = std::to_array<Correction>({
        {33, 5.4f},
        {36, -4.1f},
        {40, -0.5f},
        {42, 2.9f},
        {49, 2.4f},
        {54, -3.3f},
        {55, -3.1f},
        {57, 1.9f},
        {60, -2.2f},
        {62, -3.2f},
        {78, 1.5f},
        {79, 0.5f},
        {82, 1.0f},
    });

    float Find(std::span<const Correction> corrections, int number) {
      const auto found =
          std::ranges::find(corrections, number, &Correction::first);
      return found == corrections.end() ? 0.0f : found->second;
    }

  }  // namespace

  float InstrumentCorrection(int program) {
    return Find(INSTRUMENTS, program);
  }

  float DrumCorrection(int kit, int key) {
    switch (kit) {
      case 0:
        return Find(STANDARD_KIT, key);
      case 16:
        return Find(POWER_KIT, key);
      case 24:
        return Find(ELECTRONIC_KIT, key);
      case 25:
        return Find(ANALOG_KIT, key);
      default:
        return 0.0f;
    }
  }

}  // namespace ace::sound
