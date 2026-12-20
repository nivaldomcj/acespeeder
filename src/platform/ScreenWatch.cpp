#include "platform/ScreenWatch.hpp"

#include <SDL3/SDL.h>

#ifdef SDL_PLATFORM_WINDOWS
#include <utility>
#include <windows.h>
#include <wtsapi32.h>
#endif

namespace ace::platform {

#ifdef SDL_PLATFORM_WINDOWS

  // A window that is never shown, because Windows sends its news to windows.
  // SDL neither asks for them nor passes on those it gets.
  struct ScreenWatch::Signals {
    static constexpr const wchar_t* NAME = L"AceSpeeder screen watch";

    Signals() {
      const HINSTANCE program = GetModuleHandleW(nullptr);
      WNDCLASSEXW look{};
      look.cbSize = sizeof(look);
      look.lpfnWndProc = &HandleMessage;
      look.hInstance = program;
      look.lpszClassName = NAME;
      RegisterClassExW(&look);
      window = CreateWindowExW(0, NAME, NAME, 0, 0, 0, 0, 0, nullptr, nullptr,
                               program, nullptr);
      // Before Windows is asked: it tells the display's state at once.
      SetWindowLongPtrW(window, GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(this));
      display = RegisterPowerSettingNotification(
          window, &GUID_SESSION_DISPLAY_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
      sleep = RegisterSuspendResumeNotification(window,
                                                DEVICE_NOTIFY_WINDOW_HANDLE);
      hasSession =
          WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION) != 0;
      if (display == nullptr || sleep == nullptr || !hasSession) {
        SDL_Log("The game may play on while the screen is locked or dark");
      }
    }

    ~Signals() {
      if (hasSession) {
        WTSUnRegisterSessionNotification(window);
      }
      if (sleep != nullptr) {
        UnregisterSuspendResumeNotification(sleep);
      }
      if (display != nullptr) {
        UnregisterPowerSettingNotification(display);
      }
      DestroyWindow(window);
      UnregisterClassW(NAME, GetModuleHandleW(nullptr));
    }

    Signals(const Signals&) = delete;
    Signals& operator=(const Signals&) = delete;
    Signals(Signals&&) = delete;
    Signals& operator=(Signals&&) = delete;

    static LRESULT CALLBACK HandleMessage(HWND window, UINT message,
                                          WPARAM what, LPARAM data) {
      auto* const signals =
          reinterpret_cast<Signals*>(GetWindowLongPtrW(window, GWLP_USERDATA));
      if (signals != nullptr && message == WM_WTSSESSION_CHANGE) {
        signals->FollowSession(what);
      } else if (signals != nullptr && message == WM_POWERBROADCAST) {
        signals->FollowPower(what, data);
      }
      return DefWindowProcW(window, message, what, data);
    }

    void FollowSession(WPARAM what) {
      if (what == WTS_SESSION_LOCK) {
        isLocked = true;
      } else if (what == WTS_SESSION_UNLOCK) {
        isLocked = false;
      }
      hasLeft = hasLeft || IsLeft();
    }

    void FollowPower(WPARAM what, LPARAM data) {
      if (what == PBT_APMSUSPEND) {
        isAsleep = true;
      } else if (what == PBT_APMRESUMEAUTOMATIC) {
        isAsleep = false;
      } else if (what == PBT_POWERSETTINGCHANGE) {
        const auto* const setting =
            reinterpret_cast<const POWERBROADCAST_SETTING*>(data);
        if (setting->PowerSetting == GUID_SESSION_DISPLAY_STATUS) {
          // 0 is off, 1 on and 2 dimmed.
          isDark = setting->Data[0] == 0;
        }
      }
      hasLeft = hasLeft || IsLeft();
    }

    [[nodiscard]] bool IsLeft() const {
      return isLocked || isDark || isAsleep;
    }

    HWND window = nullptr;
    HPOWERNOTIFY display = nullptr;
    HPOWERNOTIFY sleep = nullptr;
    bool hasSession = false;
    bool isLocked = false;
    bool isDark = false;
    bool isAsleep = false;
    // Since it was last asked for.
    bool hasLeft = false;
  };

  ScreenWatch::ScreenWatch() : signals(std::make_unique<Signals>()) {}

  bool ScreenWatch::IsLeft() const {
    return signals->IsLeft();
  }

  bool ScreenWatch::TakeLeaving() {
    return std::exchange(signals->hasLeft, false);
  }

#else

  struct ScreenWatch::Signals {};

  ScreenWatch::ScreenWatch() = default;

  // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
  bool ScreenWatch::IsLeft() const {
    return false;
  }

  // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
  bool ScreenWatch::TakeLeaving() {
    return false;
  }

#endif

  ScreenWatch::~ScreenWatch() = default;

}  // namespace ace::platform
