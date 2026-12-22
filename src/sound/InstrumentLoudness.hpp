#pragma once

// Some instruments of the game's sound bank, GeneralUser GS 2.0.3, are louder
// and some quieter than those of Windows XP's synthesizer, which most players
// of the original heard, so a song would sound out of balance.
namespace ace::sound {

  // How much louder an instrument has to be, in decibels, to have its place in
  // the songs. 0 for those that no song uses.
  float InstrumentCorrection(int program);
  float DrumCorrection(int kit, int key);

}  // namespace ace::sound
