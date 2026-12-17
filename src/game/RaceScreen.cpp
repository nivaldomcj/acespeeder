#include "game/RaceScreen.hpp"

#include "game/Ticks.hpp"

namespace ace::game {

  namespace {

    // On the start line. A course's own start (Course::playerStart) is where
    // the fly-by begins, before the race.
    Car CarAtStart(const Course& course, const RaceSetup& setup) {
      Car car(course, 0.0f, setup.machine, setup.power);
      car.Launch(course);
      return car;
    }

    // Seconds left in a race's tick, counted from 1. The clock goes on only
    // at the end of each.
    double TimeLeft(const Course& course, int tick) {
      constexpr double SECONDS_PER_TICK = 0.033;
      constexpr double TIME_FACTOR = 1.5;
      return course.baseTime * TIME_FACTOR - (tick - 1) * SECONDS_PER_TICK;
    }

  }  // namespace

  RaceScreen::RaceScreen(const Course& course, const RaceSetup& setup)
      : car(CarAtStart(course, setup)),
        look(course, car),
        camera(car.State().pose) {
    if (setup.mode == RaceMode::REPLAY) {
      ride.emplace(course);
    }
  }

  std::optional<RaceScreen::End> RaceScreen::Advance(const Course& course,
                                                     const Controls& controls) {
    constexpr double SECONDS_PAST = 2.0;
    ++ticks;
    if (controls.IsPressed(Control::BACK) ||
        (ride && controls.IsPressed(Control::BUTTON))) {
      return End::QUIT;
    }
    std::optional<End> end;
    if (ride) {
      ride->Advance(course, controls);
    } else if (car.State().isOnCourse) {
      end = Drive(course, controls);
    } else {
      return Fall();
    }
    if (!end && TimeLeft(course, ticks) < -SECONDS_PAST) {
      return End::FAILED;
    }
    return end;
  }

  std::optional<RaceScreen::End> RaceScreen::Drive(const Course& course,
                                                   const Controls& controls) {
    car.Advance(course, {
                            // Nothing pushes it any more when the time is up.
                            .button = controls.IsHeld(Control::BUTTON) &&
                                      TimeLeft(course, ticks) > 0.0,
                            .left = controls.IsHeld(Control::LEFT),
                            .right = controls.IsHeld(Control::RIGHT),
                        });
    look.Advance(course, car, ticks);
    camera.Advance(car.State().pose, controls);
    if (car.State().lap > course.laps) {
      return End::FINISHED;
    }
    return std::nullopt;
  }

  std::optional<RaceScreen::End> RaceScreen::Fall() {
    if (car.Fall()) {
      ++ticksOnGround;
    }
    look.Fall(car);
    camera.Stay();
    if (ticksOnGround > CLOSING_TICKS) {
      return End::FAILED;
    }
    return std::nullopt;
  }

  int RaceScreen::Ticks() const {
    return ticks;
  }

  const Car& RaceScreen::PlayersCar() const {
    return car;
  }

  const Motion& RaceScreen::Camera() const {
    return ride ? ride->Camera() : camera.Place();
  }

  CarPicture RaceScreen::PictureOfCar(float part) const {
    return ride ? ride->At(part) : look.At(part);
  }

  void RaceScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(ticks);
    car.AddTo(fingerprint);
    look.AddTo(fingerprint);
    camera.AddTo(fingerprint);
    fingerprint.Add(ticksOnGround);
    if (ride) {
      ride->AddTo(fingerprint);
    }
  }

}  // namespace ace::game
