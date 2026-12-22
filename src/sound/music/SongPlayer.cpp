#include "sound/music/SongPlayer.hpp"

#include <algorithm>
#include <cmath>

namespace ace::sound {

  namespace {

    constexpr int NOTE_OFF = 0x8;
    constexpr int NOTE_ON = 0x9;
    constexpr int CONTROL = 0xB;

    assets::MidiEvent EventOf(int kind, std::size_t channel,
                              std::size_t first) {
      return {
          .status = static_cast<std::uint8_t>(
              static_cast<std::size_t>(kind) << 4U | channel),
          .first = static_cast<std::uint8_t>(first),
      };
    }

  }  // namespace

  SongPlayer::SongPlayer(Instrument& instrument, int rate)
      : instrument(&instrument), rate(rate) {}

  void SongPlayer::Play(const assets::Song& next) {
    held.reset();
    instrument->Reset();
    nextEvent = 0;
    place = 0;
    // One without a length would never get anywhere.
    song = PlaceOf(next.length) > 0 ? &next : nullptr;
  }

  void SongPlayer::Stop() {
    LetGo();
    song = nullptr;
  }

  void SongPlayer::Render(std::span<float> stereo) {
    while (song != nullptr && !stereo.empty()) {
      while (nextEvent < song->events.size() &&
             PlaceOf(song->events.at(nextEvent).time) <= place) {
        Send(song->events.at(nextEvent));
        ++nextEvent;
      }
      const std::int64_t end = PlaceOf(song->length);
      const std::int64_t until =
          nextEvent < song->events.size()
              ? std::min(PlaceOf(song->events.at(nextEvent).time), end)
              : end;
      const std::size_t count =
          std::min(stereo.size(), static_cast<std::size_t>(until - place) * 2);
      instrument->Render(stereo.first(count));
      stereo = stereo.subspan(count);
      place += static_cast<std::int64_t>(count / 2);
      if (place >= end) {
        // Again, with what the song has turned set straight.
        constexpr std::size_t RESET_CONTROLS = 121;
        LetGo();
        for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
          instrument->Send(EventOf(CONTROL, channel, RESET_CONTROLS));
        }
        nextEvent = 0;
        place = 0;
      }
    }
    if (!stereo.empty()) {
      instrument->Render(stereo);
    }
  }

  void SongPlayer::Send(const assets::MidiEvent& event) {
    const std::size_t note =
        static_cast<std::size_t>(event.Channel()) * NOTES + event.first;
    if (event.Kind() == NOTE_ON) {
      held.set(note, event.second > 0);
    } else if (event.Kind() == NOTE_OFF) {
      held.reset(note);
    }
    instrument->Send(event);
  }

  void SongPlayer::LetGo() {
    for (std::size_t note = 0; note < held.size(); ++note) {
      if (held.test(note)) {
        instrument->Send(EventOf(NOTE_OFF, note / NOTES, note % NOTES));
      }
    }
    held.reset();
  }

  std::int64_t SongPlayer::PlaceOf(double time) const {
    return std::llround(time * rate);
  }

}  // namespace ace::sound
