#pragma once

#include "viewer/views/Models.hpp"
#include "viewer/views/ShownLook.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <variant>
#include <vector>

namespace ace::viewer {

  // What the panel can show and change of a view, without knowing what kind
  // of view it is. Each has its value as it is now and sets another in the
  // view, which must still be there.

  struct Switch {
    std::string name;
    bool isOn = false;
    std::function<void(bool)> set;
  };

  // One of several, counted from 0.
  struct Choice {
    std::string name;
    std::vector<std::string> options;
    std::size_t picked = 0;
    std::function<void(std::size_t)> set;
  };

  struct Slider {
    std::string name;
    float value = 0.0f;
    float low = 0.0f;
    float high = 0.0f;
    // Shown after the point.
    int digits = 0;
    std::function<void(float)> set;
  };

  using Control = std::variant<Switch, Choice, Slider>;

  struct ControlGroup {
    std::string name;
    std::vector<Control> controls;
  };

  // Which textures. show: what draws the view in another look.
  Choice TexturesChoice(const Models& models, const ShownLook& look,
                        std::function<void(const ShownLook&)> show);

  // How long what moves has been moving, in ticks. Pulling at it stops the
  // time. Both variables must be the view's own.
  ControlGroup TimeGroup(float& ticks, bool& isRunning);

}  // namespace ace::viewer
