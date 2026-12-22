#pragma once

#include "assets/extractor/program/Edition.hpp"
#include "assets/extractor/program/ProgramMemory.hpp"
#include "game/course/Course.hpp"

namespace ace::assets::extractor {

  // Builds one course by running the original's own code for it. The
  // original keeps its courses as functions, not as data (docs/formats.md),
  // and so does its remix.
  class CourseReader {
  public:
    // program is that edition's AceSpeeder_window.exe.
    explicit CourseReader(Bytes program, Edition edition = Edition::ORIGINAL);

    // How many there are.
    [[nodiscard]] int Stages() const;
    [[nodiscard]] int CoursesPerStage() const;

    // stage and course count from 0, in the remix too.
    [[nodiscard]] game::Course Read(int stage, int course) const;

    // The two steps that make the track, without the scenery: run the
    // track's code, and read what it left in the program's memory. Apart
    // for the tests, which compare that memory with the running original's.
    [[nodiscard]] ProgramMemory RunTrack(int stage, int course) const;
    [[nodiscard]] game::Course ReadTrack(const ProgramMemory& memory) const;

  private:
    ProgramMemory loaded;
    Edition edition;
  };

}  // namespace ace::assets::extractor
