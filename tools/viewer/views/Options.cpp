#include "viewer/views/Options.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/TextLines.hpp"
#include "viewer/pictures/PictureFile.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ace::viewer {

  namespace {

    std::vector<std::string_view> Split(std::string_view text, char at) {
      std::vector<std::string_view> parts;
      for (;;) {
        const std::size_t end = std::min(text.find(at), text.size());
        parts.push_back(text.substr(0, end));
        if (end == text.size()) {
          return parts;
        }
        text.remove_prefix(end + 1);
      }
    }

    void ReadSize(std::string_view value, Options& options) {
      const assets::TextLines numbers({}, "--size");
      const std::vector<std::string_view> sides = Split(value, 'x');
      if (sides.size() != 2) {
        throw std::invalid_argument("--size takes two numbers: 640x480");
      }
      const int width = numbers.ToInt(sides.at(0));
      const int height = numbers.ToInt(sides.at(1));
      if (width < 1 || height < 1 || width > 8192 || height > 8192) {
        throw std::invalid_argument("--size takes sides from 1 to 8192");
      }
      options.width = static_cast<std::uint32_t>(width);
      options.height = static_cast<std::uint32_t>(height);
    }

    // Reads where something is, where its front points and where its top
    // points: 9 numbers.
    render::Placement ReadPlacement(std::string_view name,
                                    std::span<const std::string_view> parts) {
      const assets::TextLines numbers({}, name);
      if (parts.size() != 9) {
        throw std::invalid_argument(std::string(name) +
                                    " doesn't have the right count of numbers");
      }
      std::vector<float> values;
      for (const std::string_view part : parts) {
        values.push_back(numbers.ToFloat(part));
      }
      const auto vector = [&](std::size_t at) {
        return math::Vector3{
            .x = values.at(at),
            .y = values.at(at + 1),
            .z = values.at(at + 2),
        };
      };
      const math::Vector3 forward = vector(3);
      const math::Vector3 right = Cross(vector(6), forward);
      if (Length(right) == 0.0f) {
        throw std::invalid_argument(std::string(name) +
                                    ": its top can't be its front");
      }
      return {
          .position = vector(0),
          .orientation =
              {
                  .right = Normalized(right),
                  .up = Normalized(Cross(forward, right)),
                  .forward = Normalized(forward),
              },
      };
    }

    void ReadMachine(std::string_view value, Options& options) {
      const std::vector<std::string_view> parts = Split(value, ',');
      options.machine = assets::TextLines({}, "--machine").ToInt(parts.front());
      if (options.machine < 1 || options.machine > 8) {
        throw std::invalid_argument("--machine starts with 1 to 8");
      }
      options.machinePlacement =
          ReadPlacement("--machine", std::span(parts).subspan(1));
    }

    // For a command line that names none.
    Options WithUsualSize(Options options) {
      if (!options.picture.empty()) {
        // The original's own, to compare with it.
        options.width = 640;
        options.height = 480;
      }
      return options;
    }

  }  // namespace

  Options ReadOptions(std::span<const std::string_view> arguments) {
    Options options;
    const bool hasSize =
        std::ranges::find(arguments, "--size") != arguments.end();
    while (!arguments.empty()) {
      const std::string_view name = arguments.front();
      arguments = arguments.subspan(1);
      if (name == "--help") {
        options.help = true;
        continue;
      }
      if (!name.starts_with("--")) {
        if (!options.subject.empty()) {
          throw std::invalid_argument("only one model or course at a time");
        }
        options.subject = name;
        continue;
      }
      if (arguments.empty()) {
        throw std::invalid_argument(std::string(name) + " needs a value");
      }
      const std::string_view value = arguments.front();
      arguments = arguments.subspan(1);
      try {
        if (name == "--data") {
          options.data = PathOf(value);
        } else if (name == "--size") {
          ReadSize(value, options);
        } else if (name == "--picture") {
          options.picture = PathOf(value);
        } else if (name == "--camera") {
          options.camera = ReadPlacement("--camera", Split(value, ','));
        } else if (name == "--machine") {
          ReadMachine(value, options);
        } else if (name == "--along") {
          options.along = assets::TextLines({}, "--along").ToFloat(value);
          if (options.along < 0.0f) {
            throw std::invalid_argument("--along starts at 0");
          }
        } else if (name == "--time") {
          options.time = assets::TextLines({}, "--time").ToFloat(value);
        } else {
          throw std::invalid_argument("unknown option " + std::string(name));
        }
      } catch (const assets::DataError& error) {
        throw std::invalid_argument(error.what());
      }
    }
    return hasSize ? options : WithUsualSize(std::move(options));
  }

}  // namespace ace::viewer
