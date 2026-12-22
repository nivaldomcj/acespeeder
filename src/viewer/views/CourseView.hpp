#pragma once

#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "render/course/DrawnCourse.hpp"
#include "render/gpu/Gpu.hpp"
#include "viewer/views/Options.hpp"
#include "viewer/views/View.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace ace::viewer {

  // Flies over the game's courses.
  class CourseView : public View {
  public:
    // Whether this names a course: its stage and number, as in 1-1. The remix's
    // are 7-1 to 9-4.
    static bool IsCourse(std::string_view name);

    CourseView(const render::Gpu& gpu, const Options& options,
               std::string_view name);

    [[nodiscard]] std::string Title() const override;
    void Step(int by) override;
    void HandleEvent(const SDL_Event& event) override;
    void Advance(float seconds) override;
    [[nodiscard]] render::Scene MakeScene() override;

  private:
    // start: how far along the course, in segments.
    void Load(float start);
    // Puts the camera behind and above a place on the road.
    void FollowRoad();
    void Fly(float seconds);

    const render::Gpu* gpu;
    std::filesystem::path data;
    render::ModelCache models;
    game::CourseNumber number;
    game::Course course;
    std::unique_ptr<render::DrawnCourse> drawn;

    math::Vector3 position;
    math::Orientation orientation;
    float ticks = 0.0f;
    int machine = 0;
    render::Placement machinePlacement;
    bool following = true;
    // How far along the course, in segments, while following.
    float along = 0.0f;
  };

}  // namespace ace::viewer
