#include "game/RaceScreen.hpp"

#include "game/Random.hpp"
#include "game/Ticks.hpp"

#include <cstddef>

namespace ace::game {

  namespace {

    // Seconds left in a race's tick, counted from 1. The clock goes on only
    // at the end of each.
    double TimeLeft(const Course& course, int tick) {
      constexpr double SECONDS_PER_TICK = 0.033;
      constexpr double TIME_FACTOR = 1.5;
      return course.baseTime * TIME_FACTOR - (tick - 1) * SECONDS_PER_TICK;
    }

  }  // namespace

  RaceScreen::RaceScreen(const Course& course, const RaceSetup& setup,
                         std::uint64_t seed)
      : isReplay(setup.mode == RaceMode::REPLAY),
        cars(LineUp(course, setup.power)),
        camera(cars.front().State().pose) {
    Random random(seed);
    machines.front() = setup.machine;
    // Original: 0x418697, in Course_Setup.
    for (std::size_t car = 1; car < machines.size(); ++car) {
      machines.at(car) = random.Below(MACHINES);
    }
    for (const Car& car : cars) {
      looks.emplace_back(course, car, random.Next());
    }
  }

  std::optional<RaceScreen::End> RaceScreen::Advance(const Course& course,
                                                     const Controls& controls) {
    constexpr double SECONDS_PAST = 2.0;
    ++ticks;
    if (controls.IsPressed(Control::BACK) ||
        (isReplay && controls.IsPressed(Control::BUTTON))) {
      return End::QUIT;
    }
    if (isFlyingBy) {
      FlyBy(course, controls);
      return std::nullopt;
    }
    if (!cars.front().State().isOnCourse) {
      return Fall();
    }
    ++raceTicks;
    const std::optional<End> end = Drive(course, controls);
    if (!end && TimeLeft(course, raceTicks) < -SECONDS_PAST) {
      return End::FAILED;
    }
    return end;
  }

  void RaceScreen::FlyBy(const Course& course, const Controls& controls) {
    // The keys do nothing yet.
    AdvanceCars(course, {});
    Car& player = cars.front();
    camera.Advance(player.State().pose, controls);
    if (player.State().lap == 1) {
      player.Launch(course);
      if (!isReplay) {
        player.TakeWheel(machines.front());
      }
      isFlyingBy = false;
    }
  }

  std::optional<RaceScreen::End> RaceScreen::Drive(const Course& course,
                                                   const Controls& controls) {
    AdvanceCars(course, {
                            // Nothing pushes it any more when the time is up.
                            .button = controls.IsHeld(Control::BUTTON) &&
                                      TimeLeft(course, raceTicks) > 0.0,
                            .left = controls.IsHeld(Control::LEFT),
                            .right = controls.IsHeld(Control::RIGHT),
                        });
    Car& player = cars.front();
    bumps.clear();
    for (std::size_t car = 1; car < cars.size(); ++car) {
      if (const auto bump = player.PushedBy(course, cars.at(car))) {
        bumps.push_back(*bump);
      }
    }
    camera.Advance(player.State().pose, controls);
    if (player.State().lap > course.laps) {
      return End::FINISHED;
    }
    return std::nullopt;
  }

  std::optional<RaceScreen::End> RaceScreen::Fall() {
    bumps.clear();
    // The others wait meanwhile.
    Car& player = cars.front();
    if (player.Fall()) {
      ++ticksOnGround;
    }
    looks.front().Fall(player);
    for (std::size_t car = 1; car < looks.size(); ++car) {
      looks.at(car).Stay();
    }
    camera.Stay();
    if (ticksOnGround > CLOSING_TICKS) {
      return End::FAILED;
    }
    return std::nullopt;
  }

  void RaceScreen::AdvanceCars(const Course& course, const CarInput& input) {
    // The screen's clock starts again at the flying start.
    const int clock = isFlyingBy ? ticks : raceTicks;
    for (std::size_t car = 0; car < cars.size(); ++car) {
      // The others take the player's keys too, as in the original: they
      // only make them lean, and a bit of difference in how they go.
      cars.at(car).Advance(course, input);
      looks.at(car).Advance(course, cars.at(car), clock);
    }
  }

  int RaceScreen::Ticks() const {
    return ticks;
  }

  bool RaceScreen::IsFlyingBy() const {
    return isFlyingBy;
  }

  int RaceScreen::RaceTicks() const {
    return raceTicks;
  }

  const std::vector<Car>& RaceScreen::Cars() const {
    return cars;
  }

  const Car& RaceScreen::PlayersCar() const {
    return cars.front();
  }

  int RaceScreen::PlaceInRace(const Course& course) const {
    return game::PlaceInRace(course, cars);
  }

  const Motion& RaceScreen::Camera() const {
    return camera.Place();
  }

  CarPicture RaceScreen::PictureOfCar(float part) const {
    return looks.front().At(part);
  }

  CarPicture RaceScreen::PictureOf(int car, float part) const {
    return looks.at(static_cast<std::size_t>(car)).At(part);
  }

  int RaceScreen::MachineOf(int car) const {
    return machines.at(static_cast<std::size_t>(car));
  }

  const std::vector<Bump>& RaceScreen::Bumps() const {
    return bumps;
  }

  void RaceScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(isReplay);
    fingerprint.Add(ticks);
    fingerprint.Add(isFlyingBy);
    fingerprint.Add(raceTicks);
    for (const Car& car : cars) {
      car.AddTo(fingerprint);
    }
    for (const CarLook& look : looks) {
      look.AddTo(fingerprint);
    }
    for (const int machine : machines) {
      fingerprint.Add(machine);
    }
    camera.AddTo(fingerprint);
    fingerprint.Add(ticksOnGround);
  }

}  // namespace ace::game
