#pragma once

namespace ace::game {

  // How much faster than usual the player's car goes, from 0 to 1, for the
  // eye: it comes quickly and goes slowly. Like the sparks it only shows.
  class Rush {
  public:
    // Once in each tick. speed: the length of the car's velocity.
    void Follow(float speed);
    // For a tick in which nothing moves.
    void Stay();

    // Part of the way (0 to 1) from the last tick but one to the last.
    [[nodiscard]] float At(float part) const;

  private:
    float before = 0.0f;
    float now = 0.0f;
  };

}  // namespace ace::game
