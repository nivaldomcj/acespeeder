#include "PlayerFiles.hpp"
#include "app/WindowMode.hpp"
#include "assets/Files.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>

using ace::app::WindowMode;
using ace::tests::TemporaryFolder;

TEST_CASE("the game starts as it was last left, in a window at first") {
  const TemporaryFolder folder("window");
  WindowMode first(folder.Path());
  CHECK(!first.IsFullscreen());
  // Nothing is written until it changes.
  first.Keep(false);
  CHECK(!std::filesystem::exists(folder.Path() / "window.txt"));
  first.Keep(true);
  CHECK(first.IsFullscreen());
  WindowMode second(folder.Path());
  CHECK(second.IsFullscreen());
  second.Keep(false);
  CHECK(!WindowMode(folder.Path()).IsFullscreen());

  ace::assets::WriteFile(folder.Path() / "window.txt", "something else");
  CHECK(!WindowMode(folder.Path()).IsFullscreen());
}

TEST_CASE("without a folder the window's mode is only for this run") {
  WindowMode mode(std::nullopt);
  mode.Keep(true);
  CHECK(mode.IsFullscreen());
}
