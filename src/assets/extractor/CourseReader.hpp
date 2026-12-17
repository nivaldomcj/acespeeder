#pragma once

#include "assets/extractor/ProgramMemory.hpp"
#include "game/Course.hpp"

namespace ace::assets::extractor {

  // Builds one course by running the original's own code for it. The
  // original keeps its courses as functions, not as data (docs/formats.md).
  class CourseReader {
  public:
    // program is AceSpeeder_window.exe.
    explicit CourseReader(Bytes program);

    // stage and course count from 0.
    [[nodiscard]] game::Course Read(int stage, int course) const;

    // The two steps that make the track, without the scenery: run the
    // track's code, and read what it left in the program's memory. Apart
    // for the tests, which compare that memory with the running original's.
    [[nodiscard]] ProgramMemory RunTrack(int stage, int course) const;
    [[nodiscard]] static game::Course ReadTrack(const ProgramMemory& memory);

  private:
    ProgramMemory loaded;
  };

}  // namespace ace::assets::extractor
