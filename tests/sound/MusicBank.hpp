#pragma once

#include "PlayerFiles.hpp"

#include <filesystem>

namespace ace::tests {

  // The sound bank the music plays with, which the build downloads.
  inline std::filesystem::path BankPath() {
    return LocalPath(".cache/downloads/GeneralUser-GS-2.0.3.sf2");
  }

}  // namespace ace::tests
