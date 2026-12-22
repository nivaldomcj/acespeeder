#pragma once

#include <stdexcept>

namespace ace::assets {

  // The player's installer or a file made from it is missing, damaged or
  // not what we support. The message is written for the player.
  class DataError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
  };

}  // namespace ace::assets
