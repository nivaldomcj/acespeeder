#include "game/player/SaveData.hpp"

#include <algorithm>
#include <cstddef>
#include <span>

namespace ace::game {

  namespace {

    // Original: 0x419b1a to 0x419b46, and 0x418fda to 0x418fee in the remix.
    constexpr std::array<float, ALL_STAGES> PARS{
        464.0f, 483.0f, 492.0f, 537.0f, 552.0f, 564.0f, 647.0f, 694.0f, 723.0f,
    };

    std::size_t IndexOf(CourseNumber course) {
      return static_cast<std::size_t>(course.Index());
    }

  }  // namespace

  Detail DetailOf(const Graphics& graphics) {
    const int number = graphics.surroundings;
    return {
        .sky = number < 3 || number == 4,
        .objects = number < 2 || number == 3 || number == 5,
        .lights = number == 0 || number == 2 || number == 3 || number == 6,
        .glow = graphics.glow,
        .skyLight = graphics.skyLight,
        .reflections = graphics.reflections,
        .shadows = graphics.shadows,
        .speedEffects = graphics.speedEffects,
        .damageSmoke = graphics.damageSmoke,
    };
  }

  int SurroundingsWith(bool sky, bool objects, bool lights) {
    int number = 0;
    while (number < Graphics::SURROUNDINGS - 1) {
      const Detail detail = DetailOf({.surroundings = number});
      if (detail.sky == sky && detail.objects == objects &&
          detail.lights == lights) {
        break;
      }
      ++number;
    }
    return number;
  }

  void Graphics::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(surroundings);
    fingerprint.Add(smoothing);
    fingerprint.Add(glow);
    fingerprint.Add(enlargedTextures);
    fingerprint.Add(skyLight);
    fingerprint.Add(reflections);
    fingerprint.Add(static_cast<int>(shadows));
    fingerprint.Add(static_cast<int>(speedEffects));
    fingerprint.Add(damageSmoke);
  }

  bool SaveData::HasRank(int stage) const {
    return bestRanks.at(static_cast<std::size_t>(stage)) != Rank::NONE;
  }

  bool SaveData::IsOpen(int stage) const {
    return stage == 0 || HasRank(stage - 1) ||
           (IsRemix(stage) && HasRank(stage));
  }

  std::optional<int> StageOpening(int machine) {
    constexpr int OPEN_FROM_START = 4;
    if (machine < OPEN_FROM_START) {
      return std::nullopt;
    }
    return machine - OPEN_FROM_START;
  }

  bool SaveData::HasMachine(int machine) const {
    const std::optional<int> stage = StageOpening(machine);
    return !stage || HasRank(*stage);
  }

  bool SaveData::HasFinishedOriginal() const {
    return std::ranges::none_of(
        std::span(bestRanks).first<static_cast<std::size_t>(STAGES)>(),
        [](Rank rank) { return rank == Rank::NONE; });
  }

  const CourseRecord& SaveData::RecordOf(CourseNumber course) const {
    return records.at(IndexOf(course));
  }

  void SaveData::Keep(CourseNumber course, double raceTime, double lap) {
    CourseRecord& record = records.at(IndexOf(course));
    record.raceTime = std::min(record.raceTime, raceTime);
    record.lap = std::min(record.lap, lap);
  }

  void SaveData::Keep(int stage, Rank rank) {
    Rank& best = bestRanks.at(static_cast<std::size_t>(stage));
    best = std::min(best, rank);
  }

  void SaveData::AddTo(Fingerprint& fingerprint) const {
    for (const CourseRecord& record : records) {
      fingerprint.Add(record.raceTime);
      fingerprint.Add(record.lap);
    }
    for (const Rank rank : bestRanks) {
      fingerprint.Add(static_cast<int>(rank));
    }
    fingerprint.Add(attractCourse);
    fingerprint.Add(attractRemixCourse);
    fingerprint.Add(attractMachine);
    options.graphics.AddTo(fingerprint);
    fingerprint.Add(options.ownGraphics.has_value());
    options.ownGraphics.value_or(Graphics{}).AddTo(fingerprint);
    fingerprint.Add(options.music);
    fingerprint.Add(options.soundEffects);
    fingerprint.Add(options.unused);
    fingerprint.Add(options.screenSize);
    fingerprint.Add(options.chosenScreenSize);
    fingerprint.Add(options.vibration);
    fingerprint.Add(options.widePicture);
    fingerprint.Add(options.fullscreen);
    fingerprint.Add(options.startsMaximized);
    fingerprint.Add(options.showsMap);
    fingerprint.Add(options.cameraView);
    fingerprint.Add(options.skipsIntro);
    const WindowSize ownSize = options.ownSize.value_or(WindowSize{});
    fingerprint.Add(ownSize.width);
    fingerprint.Add(ownSize.height);
  }

  Rank RankStage(int stage,
                 const std::array<float, COURSES_PER_STAGE>& courseTimes,
                 int retries, float power) {
    constexpr double STEP = 0.08333333333333333;
    constexpr double SPARE = 400.0;
    constexpr double SHORT = 200.0;
    constexpr double PER_RETRY = 100.0;
    // Summed in double, which holds six floats exactly.
    double sum = 0.0;
    for (int course = 0; course < CoursesIn(stage); ++course) {
      sum += courseTimes.at(static_cast<std::size_t>(course));
    }
    const auto ratio = static_cast<float>(sum / ParOf(stage));
    // Past every mark the original keeps the last run's rank, a slip: here
    // it ends as F, as it does there in a run after the start.
    int rank = RANKS;
    for (int mark = 0; mark < RANKS; ++mark) {
      if (ratio < mark * STEP + 1.0) {
        rank = mark;
        break;
      }
    }
    const double standing = retries * PER_RETRY + power;
    if (standing > SPARE) {
      --rank;
    }
    if (standing < SHORT) {
      ++rank;
    }
    return static_cast<Rank>(std::clamp(rank, 0, RANKS - 1));
  }

  float ParOf(int stage) {
    return PARS.at(static_cast<std::size_t>(stage));
  }

}  // namespace ace::game
