#include "assets/player/SaveFile.hpp"

#include "assets/files/Files.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <system_error>

namespace ace::assets {

  namespace {

    constexpr auto ORIGINALS_RECORDS = static_cast<std::size_t>(game::COURSES);
    constexpr auto ORIGINALS_RANKS = static_cast<std::size_t>(game::STAGES);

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

    // One game's part of the save, as its file has it. Each file has room
    // for 36 courses and 6 stages: what the remix has fewer of is left at
    // its first value.
    template <typename Records, typename Ranks>
    struct Progress {
      Records records;
      Ranks ranks;
    };

    auto OriginalsPart(auto& save) {
      return Progress{
          .records = std::span(save.records).first(ORIGINALS_RECORDS),
          .ranks = std::span(save.bestRanks).first(ORIGINALS_RANKS),
      };
    }

    auto RemixPart(auto& save) {
      return Progress{
          .records = std::span(save.records).subspan(ORIGINALS_RECORDS),
          .ranks = std::span(save.bestRanks).subspan(ORIGINALS_RANKS),
      };
    }

    void Read(Numbers& numbers, game::CourseRecord& record) {
      ReadInto(numbers, record.raceTime);
      ReadInto(numbers, record.lap);
    }

    void Read(Numbers& numbers, game::Rank& rank) {
      auto value = static_cast<int>(rank);
      ReadInto(numbers, value, 0, game::RANKS);
      rank = static_cast<game::Rank>(value);
    }

    template <typename Part>
    void ReadProgress(Numbers& numbers, const Part& part) {
      for (game::CourseRecord& record : part.records) {
        Read(numbers, record);
      }
      for (std::size_t i = part.records.size(); i < ORIGINALS_RECORDS; ++i) {
        game::CourseRecord unused;
        Read(numbers, unused);
      }
      for (game::Rank& rank : part.ranks) {
        Read(numbers, rank);
      }
      for (std::size_t i = part.ranks.size(); i < ORIGINALS_RANKS; ++i) {
        game::Rank unused = game::Rank::NONE;
        Read(numbers, unused);
      }
    }

    void Write(std::string& text, const game::CourseRecord& record) {
      std::format_to(std::back_inserter(text), "{:.6f}\n{:.6f}\n",
                     record.raceTime, record.lap);
    }

    void Write(std::string& text, game::Rank rank) {
      std::format_to(std::back_inserter(text), "{}\n", static_cast<int>(rank));
    }

    template <typename Part>
    void WriteProgress(std::string& text, const Part& part) {
      for (const game::CourseRecord& record : part.records) {
        Write(text, record);
      }
      for (std::size_t i = part.records.size(); i < ORIGINALS_RECORDS; ++i) {
        Write(text, game::CourseRecord{});
      }
      for (const game::Rank rank : part.ranks) {
        Write(text, rank);
      }
      for (std::size_t i = part.ranks.size(); i < ORIGINALS_RANKS; ++i) {
        Write(text, game::Rank::NONE);
      }
    }

  }  // namespace

  game::SaveData ReadSave(std::string_view text) {
    constexpr int LARGEST_SCREEN = game::Options::SCREEN_SIZES - 1;
    constexpr int GRAPHICS = game::Graphics::SURROUNDINGS - 1;
    game::SaveData save;
    Numbers numbers(text);
    ReadProgress(numbers, OriginalsPart(save));
    // The machine first, though it comes after the course in memory.
    ReadInto(numbers, save.attractMachine, 0, game::MACHINES - 1);
    ReadInto(numbers, save.attractCourse, 0, game::COURSES - 1);
    game::Options& options = save.options;
    ReadInto(numbers, options.graphics.surroundings, 0, GRAPHICS);
    ReadInto(numbers, options.music);
    ReadInto(numbers, options.soundEffects);
    if (const std::optional<int> unused = numbers.NextInt()) {
      options.unused = *unused;
    }
    ReadInto(numbers, options.screenSize, 0, LARGEST_SCREEN);
    ReadInto(numbers, options.chosenScreenSize, 0, LARGEST_SCREEN);
    return save;
  }

  std::string WriteSave(const game::SaveData& save, SaveLayout layout) {
    std::string text;
    auto out = std::back_inserter(text);
    WriteProgress(text, OriginalsPart(save));
    std::format_to(out, "{}\n{}\n", save.attractMachine, save.attractCourse);
    if (layout == SaveLayout::WHOLE) {
      const game::Options& options = save.options;
      for (const int value : {
               options.graphics.surroundings,
               static_cast<int>(options.music),
               static_cast<int>(options.soundEffects),
               options.unused,
               options.screenSize,
               options.chosenScreenSize,
           }) {
        std::format_to(out, "{}\n", value);
      }
    }
    return text;
  }

  void ReadRemixSave(std::string_view text, game::SaveData& save) {
    Numbers numbers(text);
    ReadProgress(numbers, RemixPart(save));
    int machine = 0;
    ReadInto(numbers, machine, 0, game::MACHINES - 1);
    ReadInto(numbers, save.attractRemixCourse, 0, game::REMIX_COURSES - 1);
  }

  std::string WriteRemixSave(const game::SaveData& save) {
    std::string text;
    WriteProgress(text, RemixPart(save));
    std::format_to(std::back_inserter(text), "{}\n{}\n", save.attractMachine,
                   save.attractRemixCourse);
    return text;
  }

  game::SaveData LoadSave(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error) && !error) {
      return {};
    }
    return ReadSave(ReadTextFile(file));
  }

  void StoreSave(const std::filesystem::path& file, const game::SaveData& save,
                 SaveLayout layout) {
    ReplaceFile(file, WriteSave(save, layout));
  }

  void LoadRemixSave(const std::filesystem::path& file, game::SaveData& save) {
    std::error_code error;
    if (!std::filesystem::exists(file, error) && !error) {
      return;
    }
    ReadRemixSave(ReadTextFile(file), save);
  }

  void StoreRemixSave(const std::filesystem::path& file,
                      const game::SaveData& save) {
    ReplaceFile(file, WriteRemixSave(save));
  }

}  // namespace ace::assets
