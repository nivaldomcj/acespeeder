#include "game/MenuScreen.hpp"

#include "game/Ticks.hpp"

#include <cstddef>

namespace ace::game {

  namespace {

    constexpr int CHOICES = 4;

    // One step forward or back among so many, around in a circle.
    int Around(int value, int step, int count) {
      return (value + step + count) % count;
    }

    // 1, -1 or 0 for a fresh press of one control or the other.
    int Step(const Controls& controls, Control forward, Control back) {
      return static_cast<int>(controls.IsPressed(forward)) -
             static_cast<int>(controls.IsPressed(back));
    }

    MenuScreen::Choice ChoiceFor(RaceMode mode) {
      switch (mode) {
        case RaceMode::RACING:
          return MenuScreen::Choice::RACING;
        case RaceMode::PRACTICE:
          return MenuScreen::Choice::PRACTICE;
        case RaceMode::REPLAY:
          return MenuScreen::Choice::REPLAY;
      }
    }

  }  // namespace

  MenuScreen::MenuScreen(const RaceSetup& setup)
      : choice(ChoiceFor(setup.mode)),
        course(setup.course.Index()),
        machine(setup.machine) {}

  std::optional<MenuScreen::End> MenuScreen::Advance(const Controls& controls,
                                                     const CourseSet& replays,
                                                     const SaveData& save) {
    if (leaving) {
      const bool isOver = ticks >= CLOSING_TICKS;
      ++ticks;
      return isOver ? leaving : std::nullopt;
    }
    if (onTitle) {
      AdvanceTitle(controls);
    } else {
      AdvanceChoice(controls, replays, save);
    }
    return std::nullopt;
  }

  void MenuScreen::AdvanceTitle(const Controls& controls) {
    constexpr int FIRST_PRESS = 31;
    constexpr int PATIENCE = 304;
    if (controls.IsPressed(Control::BUTTON) && ticks >= FIRST_PRESS) {
      onTitle = false;
      ticks = 0;
      return;
    }
    if (ticks >= PATIENCE) {
      Leave(End::ATTRACT);
      return;
    }
    ++ticks;
  }

  void MenuScreen::AdvanceChoice(const Controls& controls,
                                 const CourseSet& replays,
                                 const SaveData& save) {
    ++ticks;
    choice = static_cast<Choice>(
        Around(static_cast<int>(choice),
               Step(controls, Control::DOWN, Control::UP), CHOICES));
    course =
        Around(course, Step(controls, Control::RIGHT, Control::LEFT), COURSES);
    if (controls.IsPressed(Control::BACK)) {
      onTitle = true;
      ticks = 0;
      return;
    }
    if (!controls.IsPressed(Control::BUTTON)) {
      return;
    }
    if (choice == Choice::EXIT) {
      Leave(End::EXIT);
    } else if (CanStart(replays, save)) {
      Leave(End::RACE);
    }
  }

  bool MenuScreen::CanStart(const CourseSet& replays,
                            const SaveData& save) const {
    switch (choice) {
      case Choice::RACING:
      case Choice::PRACTICE:
        return save.IsOpen(CourseNumber::At(course).stage);
      case Choice::REPLAY:
        return replays.test(static_cast<std::size_t>(course));
      case Choice::EXIT:
        return true;
    }
  }

  void MenuScreen::Leave(End to) {
    leaving = to;
    ticks = 0;
  }

  RaceSetup MenuScreen::Setup() const {
    RaceSetup setup{.course = CourseNumber::At(course), .machine = machine};
    switch (choice) {
      case Choice::RACING:
      case Choice::EXIT:
        // A stage always starts with its first course.
        setup.course.course = 0;
        break;
      case Choice::PRACTICE:
        setup.mode = RaceMode::PRACTICE;
        break;
      case Choice::REPLAY:
        setup.mode = RaceMode::REPLAY;
        break;
    }
    return setup;
  }

  bool MenuScreen::IsTitle() const {
    return onTitle;
  }

  MenuScreen::Choice MenuScreen::Chosen() const {
    return choice;
  }

  void MenuScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(onTitle);
    fingerprint.Add(static_cast<int>(choice));
    fingerprint.Add(course);
    fingerprint.Add(machine);
    fingerprint.Add(ticks);
    fingerprint.Add(leaving ? static_cast<int>(*leaving) : -1);
  }

}  // namespace ace::game
