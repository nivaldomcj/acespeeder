#pragma once

#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "render/course/DrawnCourse.hpp"
#include "viewer/views/CameraAngles.hpp"
#include "viewer/views/Models.hpp"
#include "viewer/views/Options.hpp"
#include "viewer/views/View.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ace::viewer {

  // Flies over the game's courses.
  class CourseView : public View {
  public:
    // Whether this names a course: its stage and number, as in 1-1. The remix's
    // are 7-1 to 9-4.
    static bool IsCourse(std::string_view name);

    // The models must outlive it.
    CourseView(Models& models, const Options& options, const ShownLook& look,
               std::string_view name);

    [[nodiscard]] std::string Subject() const override;
    [[nodiscard]] std::string Title() const override;
    void Step(int by) override;
    void HandleEvent(const SDL_Event& event) override;
    void Advance(float seconds, bool hasKeys) override;
    [[nodiscard]] render::Scene MakeScene() override;
    [[nodiscard]] std::vector<ControlGroup> MakeControls() override;
    [[nodiscard]] const ShownLook& Look() const override;
    [[nodiscard]] std::vector<UsedTexture> ReadTextures() override;

  private:
    // Both can fail, and then leave the view as it was. start: how far along
    // the course, in segments.
    void Load(const game::CourseNumber& next, float start);
    void Show(const ShownLook& next);
    // Makes everything that is drawn.
    [[nodiscard]] std::unique_ptr<render::DrawnCourse> Dress(
        const game::Course& bare, const ShownLook& next);
    // Puts the camera behind and above a place on the road.
    void FollowRoad();
    void Fly(float seconds);
    // Which one there is, from 1 to 8, or 0 for none.
    [[nodiscard]] int Machine() const;
    void AddMachineTo(render::Scene& scene);

    [[nodiscard]] ControlGroup LookControls();
    [[nodiscard]] ControlGroup RoadControls();
    [[nodiscard]] ControlGroup CameraControls();
    [[nodiscard]] Slider PositionSlider(std::string name,
                                        float math::Vector3::* axis);
    [[nodiscard]] Slider AngleSlider(std::string name, float most,
                                     float CameraAngles::* angle);

    Models* models;
    ShownLook look;
    game::CourseNumber number;
    game::Course course;
    // Around all of its road.
    render::Box around;
    std::unique_ptr<render::DrawnCourse> drawn;

    math::Vector3 position;
    math::Orientation orientation;
    float ticks = 0.0f;
    bool isTimeRunning = true;
    // One that was told where to stand, in place of the look's, which stands
    // ahead of a camera that follows the road.
    struct PlacedMachine {
      int number = 0;
      render::Placement placement;
    };
    std::optional<PlacedMachine> placed;
    bool following = true;
    // Whether it goes along the road while following.
    bool isDriving = true;
    // How far along the course, in segments, while following.
    float along = 0.0f;
  };

}  // namespace ace::viewer
