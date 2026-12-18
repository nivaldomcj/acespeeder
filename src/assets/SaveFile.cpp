#include "assets/SaveFile.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <system_error>

namespace ace::assets {

  namespace {

    // The numbers of the file one by one, as the original's fscanf takes
    // them: whatever space is between them. Once one is damaged, none after
    // it is read, as in the original.
    class Numbers {
    public:
      explicit Numbers(std::string_view text) : rest(text) {}

      std::optional<int> NextInt() {
        std::string_view word = NextWord();
        // fscanf takes a plus; from_chars doesn't.
        if (word.starts_with('+') && word.size() > 1 && word.at(1) != '-') {
          word.remove_prefix(1);
        }
        int number = 0;
        const char* const end = std::to_address(word.end());
        const auto result =
            std::from_chars(std::to_address(word.begin()), end, number);
        if (word.empty() || result.ec != std::errc{} || result.ptr != end) {
          return Damaged<int>();
        }
        return number;
      }

      std::optional<double> NextDouble() {
        const std::string_view word = NextWord();
        if (word.empty() || word.find_first_not_of("0123456789+-.eE") !=
                                std::string_view::npos) {
          return Damaged<double>();
        }
        // strtod, as in TextLines.cpp: Apple's from_chars has no doubles
        // before iOS 26 and macOS 26. It follows the C locale, which
        // neither the game nor SDL changes.
        const std::string copy(word);
        char* end = nullptr;
        const double number = std::strtod(copy.c_str(), &end);
        if (*end != '\0' || !std::isfinite(number)) {
          return Damaged<double>();
        }
        return number;
      }

    private:
      std::string_view NextWord() {
        constexpr std::string_view SPACES = " \t\r\n";
        if (isDamaged) {
          return {};
        }
        const std::size_t first = rest.find_first_not_of(SPACES);
        if (first == std::string_view::npos) {
          rest = {};
          return {};
        }
        rest.remove_prefix(first);
        const std::size_t end =
            std::min(rest.find_first_of(SPACES), rest.size());
        const std::string_view word = rest.substr(0, end);
        rest.remove_prefix(end);
        return word;
      }

      template <typename T>
      std::optional<T> Damaged() {
        isDamaged = true;
        return std::nullopt;
      }

      std::string_view rest;
      bool isDamaged = false;
    };

    // A number from the file if it is one and in its range, else the value
    // there was.
    void ReadInto(Numbers& numbers, int& field, int lowest, int highest) {
      const std::optional<int> number = numbers.NextInt();
      if (number && *number >= lowest && *number <= highest) {
        field = *number;
      }
    }

    void ReadInto(Numbers& numbers, bool& field) {
      if (const std::optional<int> number = numbers.NextInt()) {
        field = *number != 0;
      }
    }

    // No race takes no time: the 0 a short file leaves in the original is
    // read as no time at all.
    void ReadInto(Numbers& numbers, double& time) {
      const std::optional<double> number = numbers.NextDouble();
      if (number && *number > 0.0) {
        time = *number;
      }
    }

  }  // namespace

  game::SaveData ReadSave(std::string_view text) {
    constexpr int LARGEST_SCREEN = 2;
    constexpr int GRAPHICS = 7;
    game::SaveData save;
    Numbers numbers(text);
    for (game::CourseRecord& record : save.records) {
      ReadInto(numbers, record.raceTime);
      ReadInto(numbers, record.lap);
    }
    for (game::Rank& rank : save.bestRanks) {
      auto value = static_cast<int>(rank);
      ReadInto(numbers, value, 0, game::RANKS);
      rank = static_cast<game::Rank>(value);
    }
    // The machine first, though it comes after the course in memory.
    ReadInto(numbers, save.attractMachine, 0, game::MACHINES - 1);
    ReadInto(numbers, save.attractCourse, 0, game::COURSES - 1);
    game::Options& options = save.options;
    ReadInto(numbers, options.graphics, 0, GRAPHICS);
    ReadInto(numbers, options.music);
    ReadInto(numbers, options.soundEffects);
    if (const std::optional<int> unused = numbers.NextInt()) {
      options.unused = *unused;
    }
    ReadInto(numbers, options.screenSize, 0, LARGEST_SCREEN);
    ReadInto(numbers, options.chosenScreenSize, 0, LARGEST_SCREEN);
    return save;
  }

  std::string WriteSave(const game::SaveData& save) {
    std::string text;
    auto out = std::back_inserter(text);
    for (const game::CourseRecord& record : save.records) {
      std::format_to(out, "{:.6f}\n{:.6f}\n", record.raceTime, record.lap);
    }
    for (const game::Rank rank : save.bestRanks) {
      std::format_to(out, "{}\n", static_cast<int>(rank));
    }
    const game::Options& options = save.options;
    for (const int value : {
             save.attractMachine,
             save.attractCourse,
             options.graphics,
             static_cast<int>(options.music),
             static_cast<int>(options.soundEffects),
             options.unused,
             options.screenSize,
             options.chosenScreenSize,
         }) {
      std::format_to(out, "{}\n", value);
    }
    return text;
  }

  game::SaveData LoadSave(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error) && !error) {
      return {};
    }
    return ReadSave(ReadTextFile(file));
  }

  void StoreSave(const std::filesystem::path& file,
                 const game::SaveData& save) {
    std::filesystem::path next = file;
    next += ".new";
    WriteFile(next, WriteSave(save));
    std::error_code error;
    std::filesystem::rename(next, file, error);
    if (error) {
      throw DataError("cannot write " + file.string() + ": " + error.message());
    }
  }

}  // namespace ace::assets
