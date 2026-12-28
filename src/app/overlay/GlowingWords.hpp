#pragma once

#include "app/overlay/Overlay.hpp"
#include "game/screens/RaceScreen.hpp"

// The pictures that shine over a screen: each comes and goes in a way of its
// own. progress: how far along it is.
namespace ace::app {

  // A race's big word, coming from 0 to 1 and going from 1 to 2. margin: how
  // many units the picture has beside the original's, from outside of which
  // one of them comes. Original: 0x41e1e0 to 0x41eaa0.
  SheetPart BigWord(const game::RaceScreen::Message& message,
                    float margin = 0.0f);

  // The game's name on the title, whole from 1 on. Original: 0x41df60.
  SheetPart TitleName(float progress);

  // The game's name at the end of the course demo's flight, gone at 1.
  // Original: 0x41e0a0.
  SheetPart DemoName(float progress);

  // One of the three bars of the machines' page, from the top, for a value
  // out of 100, a unit long for each. The original's are 40 units and 0.6
  // for each, so its low ones look high. Original: 0x41ed40.
  SheetPart MachineBar(int bar, int value);

}  // namespace ace::app
