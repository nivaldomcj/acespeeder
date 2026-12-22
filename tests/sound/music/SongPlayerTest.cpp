#include "sound/music/SongPlayer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

using ace::assets::MidiEvent;
using ace::assets::Song;
using ace::sound::SongPlayer;

namespace {

  // Writes down what it is told and when, counting the samples it made.
  class Notebook final : public ace::sound::Instrument {
  public:
    void Reset() override {
      Note("reset");
    }
    void Send(const MidiEvent& event) override {
      // The controllers set straight at a loop, once for all channels.
      if (event.Kind() == 0xB) {
        if (event.Channel() == 0) {
          Note("straight");
        }
        return;
      }
      const bool isOn = event.Kind() == 0x9 && event.second > 0;
      Note((isOn ? "on " : "off ") + std::to_string(event.first));
    }
    void Render(std::span<float> stereo) override {
      std::ranges::fill(stereo, 1.0f);
      made += stereo.size() / 2;
    }

    [[nodiscard]] std::vector<std::string> Take() {
      return std::exchange(notes, {});
    }

  private:
    void Note(const std::string& what) {
      notes.push_back(std::to_string(made) + " " + what);
    }

    std::size_t made = 0;
    std::vector<std::string> notes;
  };

  MidiEvent NoteOn(double time, std::uint8_t note) {
    return {.time = time, .status = 0x90, .first = note, .second = 100};
  }

  MidiEvent NoteOff(double time, std::uint8_t note) {
    return {.time = time, .status = 0x80, .first = note};
  }

  // 100 samples a second.
  class Band {
  public:
    std::vector<std::string> Run(std::size_t count) {
      // In pieces of no special size.
      constexpr std::size_t PIECE = 7;
      while (count > 0) {
        const std::size_t now = std::min(count, PIECE);
        std::vector<float> stereo(now * 2, 0.0f);
        player.Render(stereo);
        CHECK(std::ranges::count(stereo, 1.0f) ==
              static_cast<std::ptrdiff_t>(stereo.size()));
        count -= now;
      }
      return notebook.Take();
    }
    SongPlayer& Player() {
      return player;
    }

  private:
    Notebook notebook;
    SongPlayer player{notebook, 100};
  };

  using Notes = std::vector<std::string>;

}  // namespace

TEST_CASE("a song is played in time, over and over") {
  const Song song{
      .events = {NoteOn(0.1, 60), NoteOff(0.25, 60), NoteOn(0.25, 62)},
      .length = 0.5,
  };
  Band band;
  CHECK(band.Run(10).empty());
  band.Player().Play(song);
  CHECK(band.Run(40) == Notes{"10 reset", "20 on 60", "35 off 60", "35 on 62"});
  // At its end the note that is left is let go of.
  CHECK(band.Run(30) == Notes{"60 off 62", "60 straight", "70 on 60"});
}

TEST_CASE("a song that is stopped lets go of its notes and starts anew") {
  const Song song{
      .events = {NoteOn(0.0, 60), NoteOn(0.1, 62)},
      .length = 1.0,
  };
  Band band;
  band.Player().Play(song);
  CHECK(band.Run(20) == Notes{"0 reset", "0 on 60", "10 on 62"});
  band.Player().Stop();
  CHECK(band.Run(200) == Notes{"20 off 60", "20 off 62"});
  band.Player().Play(song);
  CHECK(band.Run(5) == Notes{"220 reset", "220 on 60"});
}

TEST_CASE("a song without a length is not played") {
  const Song song{.events = {NoteOn(0.0, 60)}};
  Band band;
  band.Player().Play(song);
  CHECK(band.Run(20) == Notes{"0 reset"});
}
