#pragma once

#include "viewer/views/Controls.hpp"
#include "viewer/views/View.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string_view>
#include <variant>

namespace ace::tests {

  // The view's control of this kind and name, or none.
  template <class Kind>
  std::optional<Kind> FindControl(viewer::View& view, std::string_view name) {
    for (const viewer::ControlGroup& group : view.MakeControls()) {
      for (const viewer::Control& control : group.controls) {
        const Kind* const found = std::get_if<Kind>(&control);
        if (found != nullptr && found->name == name) {
          return *found;
        }
      }
    }
    return std::nullopt;
  }

  // The same where it must be there: the test ends without it.
  template <class Kind>
  Kind FoundControl(viewer::View& view, std::string_view name) {
    std::optional<Kind> found = FindControl<Kind>(view, name);
    INFO("the control " << name);
    REQUIRE(found.has_value());
    return found.value_or(Kind{});
  }

}  // namespace ace::tests
