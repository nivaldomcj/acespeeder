// ace_extract: turns the player's copy of the game into the data folder the
// game reads. The build scripts run it.
#include "assets/Files.hpp"
#include "assets/extractor/FontPackage.hpp"
#include "assets/extractor/Installer.hpp"
#include "assets/extractor/SoundBank.hpp"

#include <cstddef>
#include <exception>
#include <format>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

using ace::assets::ReadFile;
using ace::assets::extractor::Cabinet;
using ace::assets::extractor::FontPackage;
using ace::assets::extractor::Installer;
using ace::assets::extractor::SoundBank;

namespace {

  constexpr std::string_view USAGE =
      "usage: ace_extract <acespeeder.exe> <folder>\n"
      "         makes the game's data folder from its installer\n"
      "       ace_extract --icon <acespeeder.exe> <.icon, .ico, .png or res>\n"
      "         makes the app's icon, for Apple's Icon Composer, Windows,\n"
      "         Linux or Android\n"
      "       ace_extract --list <acespeeder.exe>\n"
      "         lists the files in the installer\n"
      "       ace_extract --font-license <arialb32.exe>\n"
      "         shows the license of Microsoft's Arial Black package\n"
      "       ace_extract --font <arialb32.exe> <folder>\n"
      "         adds the font to the game's data folder\n"
      "       ace_extract --bank <file.dls or file.sf2> <folder>\n"
      "         adds the sound bank that plays the music\n";

  // Returns the program's exit code.
  int Run(const std::vector<std::string_view>& arguments) {
    if (arguments.size() == 2 && arguments.at(0) == "--list") {
      const Installer installer(ReadFile(arguments.at(1)));
      for (const Cabinet::File& file : installer.Files()) {
        std::cout << std::format("{:>8}  {}\n", file.size, file.name);
      }
      return 0;
    }
    if (arguments.size() == 3 && arguments.at(0) == "--icon") {
      Installer(ReadFile(arguments.at(1))).WriteIcon(arguments.at(2));
      return 0;
    }
    if (arguments.size() == 2 && arguments.at(0) == "--font-license") {
      std::cout << FontPackage(ReadFile(arguments.at(1))).License() << '\n';
      return 0;
    }
    if (arguments.size() == 3 && arguments.at(0) == "--font") {
      FontPackage(ReadFile(arguments.at(1))).WriteFont(arguments.at(2));
      return 0;
    }
    if (arguments.size() == 3 && arguments.at(0) == "--bank") {
      SoundBank(ReadFile(arguments.at(1))).WriteTo(arguments.at(2));
      return 0;
    }
    if (arguments.size() == 2 && !arguments.at(0).starts_with('-')) {
      Installer(ReadFile(arguments.at(0))).WriteData(arguments.at(1));
      std::cout << "The game's data is in " << arguments.at(1) << '\n';
      return 0;
    }
    std::cerr << USAGE;
    return 2;
  }

}  // namespace

int main(int argc, char* argv[]) {
  try {
    const std::span<char*> all(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> arguments(all.begin() + 1, all.end());
    return Run(arguments);
  } catch (const std::exception& error) {
    std::cerr << "ace_extract: " << error.what() << '\n';
    return 1;
  }
}
