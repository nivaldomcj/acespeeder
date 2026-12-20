#include "platform/ScreenWatch.hpp"

#include <SDL3/SDL_platform_defines.h>
#include <catch2/catch_test_macros.hpp>

#ifdef SDL_PLATFORM_WINDOWS
#include <windows.h>
#include <wtsapi32.h>
#endif

using ace::platform::ScreenWatch;

TEST_CASE("the player is at the screen when the game starts") {
  ScreenWatch watch;
  CHECK_FALSE(watch.IsLeft());
  CHECK_FALSE(watch.TakeLeaving());
}

#ifdef SDL_PLATFORM_WINDOWS

namespace {

  // This program's own: the game may be running too.
  HWND WatchWindow() {
    HWND window = nullptr;
    DWORD owner = 0;
    do {
      window =
          FindWindowExW(nullptr, window, L"AceSpeeder screen watch", nullptr);
      GetWindowThreadProcessId(window, &owner);
    } while (window != nullptr && owner != GetCurrentProcessId());
    return window;
  }

  // What Windows sends, without locking anything.
  void Send(UINT message, WPARAM what, LPARAM data = 0) {
    const HWND window = WatchWindow();
    REQUIRE(window != nullptr);
    SendMessageW(window, message, what, data);
  }

  // 0 is off, 1 on and 2 dimmed.
  void SendDisplay(DWORD state) {
    POWERBROADCAST_SETTING setting{};
    setting.PowerSetting = GUID_SESSION_DISPLAY_STATUS;
    setting.DataLength = sizeof(state);
    // The state fits where the structure keeps its first byte.
    setting.Data[0] = static_cast<UCHAR>(state);
    Send(WM_POWERBROADCAST, PBT_POWERSETTINGCHANGE,
         reinterpret_cast<LPARAM>(&setting));
  }

}  // namespace

TEST_CASE("a locked screen is left until it is unlocked") {
  const ScreenWatch watch;
  Send(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
  CHECK(watch.IsLeft());
  Send(WM_WTSSESSION_CHANGE, WTS_SESSION_UNLOCK);
  CHECK_FALSE(watch.IsLeft());
}

TEST_CASE("a dark screen is left, a dimmed one isn't") {
  const ScreenWatch watch;
  SendDisplay(0);
  CHECK(watch.IsLeft());
  SendDisplay(1);
  CHECK_FALSE(watch.IsLeft());
  SendDisplay(2);
  CHECK_FALSE(watch.IsLeft());
}

TEST_CASE("a sleeping computer is left until it wakes") {
  const ScreenWatch watch;
  Send(WM_POWERBROADCAST, PBT_APMSUSPEND);
  CHECK(watch.IsLeft());
  Send(WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC);
  CHECK_FALSE(watch.IsLeft());
}

TEST_CASE("after sleep the screen is left until it is unlocked too") {
  const ScreenWatch watch;
  Send(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
  SendDisplay(0);
  Send(WM_POWERBROADCAST, PBT_APMSUSPEND);
  Send(WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC);
  SendDisplay(1);
  CHECK(watch.IsLeft());
  Send(WM_WTSSESSION_CHANGE, WTS_SESSION_UNLOCK);
  CHECK_FALSE(watch.IsLeft());
}

TEST_CASE("a second watch starts anew") {
  {
    const ScreenWatch first;
    Send(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
    CHECK(first.IsLeft());
  }
  ScreenWatch second;
  CHECK_FALSE(second.IsLeft());
  CHECK_FALSE(second.TakeLeaving());
  Send(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
  CHECK(second.IsLeft());
}

TEST_CASE("a screen left for a moment only is noticed, and once") {
  ScreenWatch watch;
  SendDisplay(0);
  SendDisplay(1);
  CHECK_FALSE(watch.IsLeft());
  CHECK(watch.TakeLeaving());
  CHECK_FALSE(watch.TakeLeaving());
}

#endif
