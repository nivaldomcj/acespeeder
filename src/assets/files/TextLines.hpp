#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets {

  // Reads the lines of one of our text files, leaving out empty ones and
  // comments (#). Its errors name the file and the line.
  class TextLines {
  public:
    // Both must outlive this object.
    TextLines(std::string_view text, std::string_view fileName);

    // Moves to the next line. Returns false at the end of the file.
    bool Next();

    // The current line, without the spaces around it.
    [[nodiscard]] std::string_view Line() const;

    // The current line's words, by the spaces and tabs between them.
    [[nodiscard]] std::vector<std::string_view> Words() const;

    // Moves to the next line and returns the values after its first word,
    // which must be this keyword with this many values.
    std::vector<std::string_view> Expect(std::string_view keyword,
                                         std::size_t valueCount);

    // The whole value as a number. Throws when it is anything else.
    [[nodiscard]] int ToInt(std::string_view value) const;
    [[nodiscard]] float ToFloat(std::string_view value) const;
    [[nodiscard]] double ToDouble(std::string_view value) const;

    // Throws a DataError about the current line.
    [[noreturn]] void Fail(std::string_view why) const;

  private:
    std::string_view rest;
    std::string_view fileName;
    std::string_view line;
    int lineNumber = 0;
  };

  // The text without the spaces, tabs and carriage returns around it.
  std::string_view Trim(std::string_view text);

  // The whole value as a number; none for anything else.
  std::optional<int> ParseInt(std::string_view value);

  // The shortest decimal that reads back as exactly the same number.
  std::string ToText(float value);
  std::string ToText(double value);

}  // namespace ace::assets
