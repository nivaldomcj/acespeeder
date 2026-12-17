#pragma once

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <string_view>

namespace ace::tests {

  // The text with the first from, which must be there, changed into to.
  inline std::string Replaced(std::string text, std::string_view from,
                              std::string_view to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
  }

}  // namespace ace::tests
