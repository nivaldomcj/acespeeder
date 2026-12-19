#include "game/CourseDemoScreen.hpp"

#include "game/Grid.hpp"
#include "game/Ticks.hpp"

#include <algorithm>

namespace ace::game {

  CourseDemoScreen::CourseDemoScreen(const Course& course, std::uint64_t seed)
      : car(DemoCar(course)),
        look(course, car),
        camera(car.State()),
        cameraPlace(camera.Place()) {
    Random random(seed);
    dressing = DressCourse(course, random);
  }

  bool CourseDemoScreen::Advance(const Course& course,
                                 const Controls& controls) {
    if (controls.IsPressed(Control::BUTTON)) {
      end = std::min(end, ticks + CLOSING_TICKS);
    }
    // The keys only make it lean, as in the original.
    car.Advance(course, {
                            .left = controls.IsHeld(Control::LEFT),
                            .right = controls.IsHeld(Control::RIGHT),
                        });
    look.Advance(course, car, ticks + 1);
    camera.Advance(course, car.State(), controls, ticks);
    cameraPlace.MoveTo(camera.Place());
    const bool isOver = ticks >= end;
    ++ticks;
    return isOver;
  }

  const CourseDressing& CourseDemoScreen::Dressing() const {
    return dressing;
  }

  int CourseDemoScreen::Ticks() const {
    return ticks;
  }

  const Motion& CourseDemoScreen::Camera() const {
    return cameraPlace;
  }

  const Car& CourseDemoScreen::PlayersCar() const {
    return car;
  }

  CarPicture CourseDemoScreen::PictureOfCar(float part) const {
    return look.At(part);
  }

  void CourseDemoScreen::AddTo(Fingerprint& fingerprint) const {
    dressing.AddTo(fingerprint);
    fingerprint.Add(ticks);
    fingerprint.Add(end);
    car.AddTo(fingerprint);
    look.AddTo(fingerprint);
    camera.AddTo(fingerprint);
    cameraPlace.AddTo(fingerprint);
  }

}  // namespace ace::game
