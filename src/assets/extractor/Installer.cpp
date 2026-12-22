#include "assets/extractor/Installer.hpp"

#include "assets/extractor/archive/Sha256.hpp"
#include "assets/extractor/program/CourseReader.hpp"
#include "assets/extractor/program/IconReader.hpp"
#include "assets/extractor/program/TextReader.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/DataFolder.hpp"
#include "assets/files/Files.hpp"
#include "assets/formats/CourseFile.hpp"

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

    // Each game names its own.
    constexpr Kind REPLAYS{.ending = ".dat", .folder = "replays"};

    // The files the game reads. The programs, their libraries and the
    // manuals are left out.
    constexpr std::array<Kind, 5> KINDS{
        {
            {.ending = ".x", .folder = "models"},
            {.ending = ".bmp", .folder = "textures"},
            REPLAYS,
            {.ending = ".wav", .folder = "sounds"},
            {.ending = ".mid", .folder = "music"},
        },
    };

    std::vector<std::uint8_t> Checked(std::vector<std::uint8_t> content,
                                      Edition edition) {
      const bool isRemix = edition == Edition::REMIX;
      if (Sha256(content) !=
          (isRemix ? DataFolder::REMIX_SHA256 : DataFolder::INSTALLER_SHA256)) {
        throw DataError(
            isRemix ? "this is not the remix's installer we support: "
                      "acespeederremix.exe, 2,710,580 bytes. Without that file "
                      "the game is made with the original's stages only"
                    : "this is not the installer we support: acespeeder.exe, "
                      "version 1.00, 2,616,058 bytes");
      }
      return content;
    }

  }  // namespace

  Installer::Installer(std::vector<std::uint8_t> content, Edition edition)
      : edition(edition),
        content(Checked(std::move(content), edition)),
        cabinet(Cabinet::FindIn(this->content)) {}

  const std::vector<Cabinet::File>& Installer::Files() const {
    return cabinet.Files();
  }

  void Installer::WriteData(const std::filesystem::path& folder,
                            const std::optional<Installer>& remix) const {
    const std::vector<std::uint8_t> unpacked = cabinet.Unpack();

    DataFolder::Begin(folder);
    for (const Kind& kind : KINDS) {
      WriteFiles(folder / kind.folder, unpacked, kind.ending);
    }
    WriteCourses(folder, unpacked, 0);
    if (remix) {
      const std::vector<std::uint8_t> others = remix->cabinet.Unpack();
      remix->WriteFiles(folder / REPLAYS.folder, others, REPLAYS.ending);
      remix->WriteCourses(folder, others, game::STAGES);
    }
    const Bytes program = cabinet.Find(PROGRAM).In(unpacked);
    WriteFile(folder / "texts.txt", ReadTexts(ProgramMemory(program)).Write());
    DataFolder::Finish(folder, remix.has_value());
  }

  void Installer::WriteFiles(const std::filesystem::path& folder,
                             Bytes unpacked, std::string_view ending) const {
    std::filesystem::create_directories(folder);
    for (const Cabinet::File& file : Files()) {
      if (file.name.ends_with(ending)) {
        WriteFile(folder / file.name, file.In(unpacked));
      }
    }
  }

  void Installer::WriteCourses(const std::filesystem::path& folder,
                               Bytes unpacked, int firstStage) const {
    const CourseReader courses(cabinet.Find(PROGRAM).In(unpacked), edition);
    std::filesystem::create_directories(folder / "courses");
    for (int stage = 0; stage < courses.Stages(); ++stage) {
      for (int course = 0; course < courses.CoursesPerStage(); ++course) {
        WriteFile(folder / CourseFileName(firstStage + stage, course),
                  WriteCourse(courses.Read(stage, course)));
      }
    }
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
