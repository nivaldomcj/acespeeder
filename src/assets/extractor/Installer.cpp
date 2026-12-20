#include "assets/extractor/Installer.hpp"

#include "assets/CourseFile.hpp"
#include "assets/DataError.hpp"
#include "assets/DataFolder.hpp"
#include "assets/Files.hpp"
#include "assets/extractor/CourseReader.hpp"
#include "assets/extractor/IconReader.hpp"
#include "assets/extractor/Sha256.hpp"
#include "assets/extractor/TextReader.hpp"

#include <array>
#include <utility>

namespace ace::assets::extractor {

  namespace {

    // The program the courses, the texts and the icon come from.
    constexpr std::string_view PROGRAM = "AceSpeeder_window.exe";

    struct Kind {
      std::string_view ending;
      std::string_view folder;
    };

    // The files the game reads. The programs, their libraries and the
    // manuals are left out.
    constexpr std::array<Kind, 5> KINDS{
        {
            {.ending = ".x", .folder = "models"},
            {.ending = ".bmp", .folder = "textures"},
            {.ending = ".dat", .folder = "replays"},
            {.ending = ".wav", .folder = "sounds"},
            {.ending = ".mid", .folder = "music"},
        },
    };

    std::vector<std::uint8_t> Checked(std::vector<std::uint8_t> content) {
      if (Sha256(content) != DataFolder::INSTALLER_SHA256) {
        throw DataError(
            "this is not the installer we support: acespeeder.exe, version "
            "1.00, 2,616,058 bytes");
      }
      return content;
    }

  }  // namespace

  Installer::Installer(std::vector<std::uint8_t> content)
      : content(Checked(std::move(content))),
        cabinet(Cabinet::FindIn(this->content)) {}

  const std::vector<Cabinet::File>& Installer::Files() const {
    return cabinet.Files();
  }

  void Installer::WriteData(const std::filesystem::path& folder) const {
    const std::vector<std::uint8_t> unpacked = cabinet.Unpack();

    DataFolder::Begin(folder);
    for (const Kind& kind : KINDS) {
      std::filesystem::create_directories(folder / kind.folder);
      for (const Cabinet::File& file : Files()) {
        if (file.name.ends_with(kind.ending)) {
          WriteFile(folder / kind.folder / file.name, file.In(unpacked));
        }
      }
    }

    const Bytes program = cabinet.Find(PROGRAM).In(unpacked);
    const CourseReader courses(program);
    std::filesystem::create_directories(folder / "courses");
    for (int stage = 0; stage < game::STAGES; ++stage) {
      for (int course = 0; course < game::COURSES_PER_STAGE; ++course) {
        WriteFile(folder / CourseFileName(stage, course),
                  WriteCourse(courses.Read(stage, course)));
      }
    }
    WriteFile(folder / "texts.txt", ReadTexts(ProgramMemory(program)).Write());
    DataFolder::Finish(folder);
  }

  void Installer::WriteIcon(const std::filesystem::path& path) const {
    const AppIcon icon = ReadIcon(ProgramMemory(ReadFile(PROGRAM)));
    if (path.extension() == ".ico") {
      WriteFile(path, icon.windows);
    } else if (path.extension() == ".png") {
      WriteFile(path, icon.picture);
    } else if (path.filename() == "res") {
      icon.WriteToAndroid(path);
    } else {
      icon.WriteTo(path);
    }
  }

  std::vector<std::uint8_t> Installer::ReadFile(std::string_view name) const {
    return cabinet.ReadFile(name);
  }

}  // namespace ace::assets::extractor
