#include "assets/files/TextLines.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <memory>
#include <optional>
#include <span>

namespace ace::assets {

  namespace {

    constexpr std::string_view SPACES = " \t\r";

    // Takes only what ToText writes: no "nan", "inf", hex or spaces, which
    // the C library would take too.
    //
    // parse is strtof or strtod, rather than std::from_chars, which Apple
    // has for floating point only from iOS 26 and macOS 26. They follow the
    // C locale, which neither the game nor SDL changes.
    template <typename T>
    std::optional<T> ParseDecimal(std::string_view value,
                                  T (*parse)(const char*, char**)) {
      if (value.empty() ||
          value.find_first_not_of("0123456789+-.e") != std::string_view::npos) {
        return std::nullopt;
      }
      const std::string text(value);
      char* end = nullptr;
      const T number = parse(text.c_str(), &end);
      if (*end != '\0' || !std::isfinite(number)) {
        return std::nullopt;
      }
      return number;
    }

    template <typename T>
    std::string Shortest(T value) {
      std::array<char, 32> buffer{};
      const std::span<char> all(buffer);
      const auto result = std::to_chars(std::to_address(all.begin()),
                                        std::to_address(all.end()), value);
      return {buffer.data(), result.ptr};
    }

  }  // namespace

  TextLines::TextLines(std::string_view text, std::string_view fileName)
      : rest(text), fileName(fileName) {}

  bool TextLines::Next() {
    while (!rest.empty()) {
      const std::size_t end = std::min(rest.find('\n'), rest.size());
      line = Trim(rest.substr(0, end));
      rest.remove_prefix(std::min(end + 1, rest.size()));
      ++lineNumber;
      if (!line.empty() && line.front() != '#') {
        return true;
      }
    }
    line = {};
    return false;
  }

  std::string_view TextLines::Line() const {
    return line;
  }

  std::vector<std::string_view> TextLines::Words() const {
    std::vector<std::string_view> words;
    for (std::string_view left = line; !left.empty();) {
      const std::size_t end = std::min(left.find_first_of(SPACES), left.size());
      words.push_back(left.substr(0, end));
      left = Trim(left.substr(end));
    }
    return words;
  }

  std::vector<std::string_view> TextLines::Expect(std::string_view keyword,
                                                  std::size_t valueCount) {
    Next();
    std::vector<std::string_view> words = this->Words();
    if (words.size() != valueCount + 1 || words.front() != keyword) {
      Fail(std::format("expected \"{}\" and {} values", keyword, valueCount));
    }
    words.erase(words.begin());
    return words;
  }

  int TextLines::ToInt(std::string_view value) const {
    const std::optional<int> number = ParseInt(value);
    if (!number) {
      Fail(std::format("\"{}\" is not a whole number", value));
    }
    return *number;
  }

  float TextLines::ToFloat(std::string_view value) const {
    const auto number = ParseDecimal(value, std::strtof);
    if (!number) {
      Fail(std::format("\"{}\" is not a number", value));
    }
    return *number;
  }

  double TextLines::ToDouble(std::string_view value) const {
    const auto number = ParseDecimal(value, std::strtod);
    if (!number) {
      Fail(std::format("\"{}\" is not a number", value));
    }
    return *number;
  }

  void TextLines::Fail(std::string_view why) const {
    throw DataError(std::format("{}, line {}: {}", fileName, lineNumber, why));
  }

  std::string_view Trim(std::string_view text) {
    const std::size_t first = text.find_first_not_of(SPACES);
    if (first == std::string_view::npos) {
      return {};
    }
    return text.substr(first, text.find_last_not_of(SPACES) - first + 1);
  }

  std::optional<int> ParseInt(std::string_view value) {
    int number = 0;
    const char* const end = std::to_address(value.end());
    const auto result =
        std::from_chars(std::to_address(value.begin()), end, number);
    if (result.ec != std::errc{} || result.ptr != end) {
      return std::nullopt;
    }
    return number;
  }

  std::string ToText(float value) {
    return Shortest(value);
  }

  std::string ToText(double value) {
    return Shortest(value);
  }

}  // namespace ace::assets
