#pragma once

// The ways in which the models of the screens come and go. Each gives how far
// something still is from its place, or how far open a door is, for how far
// along the movement is.
namespace ace::game {

  // Comes down from above in a swing, from 3.14 to 0: it goes a little too
  // low and comes back up. There once progress is 1.74. Original: 0x41de20.
  double SwingIn(double progress);

  // Falls from 1 to 0 and then bounces, each time less: it first lands when
  // progress is 0.5. Original: 0x41de60.
  double Bounce(double progress);

  // Opens from 0 to 1, slowly at both ends; open once progress is 1.57.
  // Original: 0x41df00.
  double SlideOpen(double progress);

}  // namespace ace::game
