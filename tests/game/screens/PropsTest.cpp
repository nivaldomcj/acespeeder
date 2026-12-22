#include "game/screens/Props.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::game::Fingerprint;
using ace::game::Prop;
using ace::game::PropKind;
using ace::game::Props;

namespace {

  Prop BoxAt(int number, float x) {
    return {
        .kind = PropKind::MODE_BOX,
        .number = number,
        .pose = {.position = {.x = x}},
    };
  }

}  // namespace

TEST_CASE("a model moves from one tick to the next") {
  Props props;
  props.Put(BoxAt(0, 10.0f));
  props.Advance();
  CHECK(props.Now().empty());
  props.Put(BoxAt(0, 20.0f));
  props.Put(BoxAt(1, 5.0f));
  CHECK(props.At(0.5f).at(0).pose.position.x == 15.0f);
  CHECK(props.At(1.0f).at(0).pose.position.x == 20.0f);
  // It was not there before, so it is where it is.
  CHECK(props.At(0.5f).at(1).pose.position.x == 5.0f);
}

TEST_CASE("a model that jumps, and all after a cut, are there at once") {
  Props props;
  props.Put(BoxAt(0, 10.0f));
  props.Put(BoxAt(1, 10.0f));
  props.Advance();
  Prop jumping = BoxAt(0, 20.0f);
  jumping.jumps = true;
  props.Put(jumping);
  props.Put(BoxAt(1, 20.0f));
  CHECK(props.At(0.5f).at(0).pose.position.x == 20.0f);
  CHECK(props.At(0.5f).at(1).pose.position.x == 15.0f);
  props.Cut();
  CHECK(props.At(0.5f).at(1).pose.position.x == 20.0f);
}

TEST_CASE("a model is on the screen once, where it was put last") {
  Props props;
  props.Put(BoxAt(0, 10.0f));
  props.Put(BoxAt(1, 11.0f));
  props.Put(BoxAt(0, 12.0f));
  REQUIRE(props.Now().size() == 2);
  CHECK(props.Now().front() == BoxAt(0, 12.0f));
  props.Remove(PropKind::MODE_BOX, 0);
  // What is not there can't be taken away.
  props.Remove(PropKind::MACHINE, 1);
  REQUIRE(props.Now().size() == 1);
  CHECK(props.Now().front() == BoxAt(1, 11.0f));
}

TEST_CASE("the models are part of the fingerprint") {
  const auto value = [](const Props& props) {
    Fingerprint fingerprint;
    props.AddTo(fingerprint);
    return fingerprint.Value();
  };
  Props one;
  one.Put(BoxAt(0, 10.0f));
  Props other;
  other.Put(BoxAt(0, 11.0f));
  CHECK(value(one) != value(other));
  other.Put(BoxAt(0, 10.0f));
  CHECK(value(one) == value(other));
}
