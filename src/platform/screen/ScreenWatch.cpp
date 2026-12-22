#include "platform/screen/ScreenWatch.hpp"

#include <SDL3/SDL.h>

#include <utility>

#ifdef SDL_PLATFORM_WINDOWS
#include <windows.h>
#include <wtsapi32.h>
#elif defined(SDL_PLATFORM_LINUX)
#include <dbus/dbus.h>
#include <memory>
#include <string_view>
#endif

namespace ace::platform {

#if defined(SDL_PLATFORM_WINDOWS) || defined(SDL_PLATFORM_LINUX)

  namespace {

    // Why the player isn't at the screen.
    struct Reasons {
      [[nodiscard]] bool IsLeft() const {
        return isLocked || isDark || isAsleep;
      }

      void Set(bool Reasons::* reason, bool isSo) {
        this->*reason = isSo;
        hasLeft = hasLeft || isSo;
      }

      bool isLocked = false;
      bool isDark = false;
      bool isAsleep = false;
      // Since it was last asked for.
      bool hasLeft = false;
    };

  }  // namespace

#endif

#ifdef SDL_PLATFORM_WINDOWS

  // A window that is never shown, because Windows sends its news to windows.
  // SDL neither asks for them nor passes on those it gets.
  struct ScreenWatch::Signals : Reasons {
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
      if (what == WTS_SESSION_LOCK || what == WTS_SESSION_UNLOCK) {
        Set(&Reasons::isLocked, what == WTS_SESSION_LOCK);
      }
    }

    void FollowPower(WPARAM what, LPARAM data) {
      if (what == PBT_APMSUSPEND || what == PBT_APMRESUMEAUTOMATIC) {
        Set(&Reasons::isAsleep, what == PBT_APMSUSPEND);
      } else if (what == PBT_POWERSETTINGCHANGE) {
        const auto* const setting =
            reinterpret_cast<const POWERBROADCAST_SETTING*>(data);
        if (setting->PowerSetting == GUID_SESSION_DISPLAY_STATUS) {
          // 0 is off, 1 on and 2 dimmed.
          Set(&Reasons::isDark, setting->Data[0] == 0);
        }
      }
    }

    // SDL's loop has brought everything already.
    void Read() {}

    HWND window = nullptr;
    HPOWERNOTIFY display = nullptr;
    HPOWERNOTIFY sleep = nullptr;
    bool hasSession = false;
  };

#elif defined(SDL_PLATFORM_LINUX)

  // Linux tells such news over D-Bus: the desktop that the screen is locked
  // or dark, systemd that the computer falls asleep. SDL says only that the
  // window can't be seen, on GNOME after three seconds and on X11 never.
  struct ScreenWatch::Signals : Reasons {
    struct Close {
      void operator()(DBusConnection* bus) const {
        dbus_connection_close(bus);
        dbus_connection_unref(bus);
      }
    };
    using Bus = std::unique_ptr<DBusConnection, Close>;

    Signals()
        : desktop(Open(DBUS_BUS_SESSION)), computer(Open(DBUS_BUS_SYSTEM)) {
      // KDE and others use the common name, the rest have their own.
      for (const char* const rule :
           {"type='signal',interface='org.freedesktop.ScreenSaver'",
            "type='signal',interface='org.gnome.ScreenSaver'",
            "type='signal',interface='org.cinnamon.ScreenSaver'",
            "type='signal',interface='org.mate.ScreenSaver'",
            "type='signal',interface='org.xfce.ScreenSaver'"}) {
        Ask(desktop, rule);
      }
      Ask(computer,
          "type='signal',interface='org.freedesktop.login1.Manager',"
          "member='PrepareForSleep'");
    }

    static Bus Open(DBusBusType type) {
      // None where there is no such bus. A connection of our own: SDL has
      // others, and reads what comes there.
      Bus bus(dbus_bus_get_private(type, nullptr));
      if (bus) {
        dbus_connection_set_exit_on_disconnect(bus.get(), FALSE);
      }
      return bus;
    }

    static void Ask(const Bus& bus, const char* rule) {
      if (bus) {
        dbus_bus_add_match(bus.get(), rule, nullptr);
        dbus_connection_flush(bus.get());
      }
    }

    void Read() {
      Read(desktop);
      Read(computer);
    }

    void Read(const Bus& bus) {
      if (!bus) {
        return;
      }
      dbus_connection_read_write(bus.get(), 0);
      while (DBusMessage* const message =
                 dbus_connection_pop_message(bus.get())) {
        Follow(message);
        dbus_message_unref(message);
      }
    }

    void Follow(DBusMessage* message) {
      const char* const name = dbus_message_get_member(message);
      dbus_bool_t isSo = FALSE;
      if (name == nullptr ||
          dbus_message_get_args(message, nullptr, DBUS_TYPE_BOOLEAN, &isSo,
                                DBUS_TYPE_INVALID) == FALSE) {
        return;
      }
      if (name == std::string_view("ActiveChanged")) {
        Set(&Reasons::isLocked, isSo != FALSE);
      } else if (name == std::string_view("PrepareForSleep")) {
        Set(&Reasons::isAsleep, isSo != FALSE);
      }
    }

    Bus desktop;
    Bus computer;
  };

#endif

#if defined(SDL_PLATFORM_WINDOWS) || defined(SDL_PLATFORM_LINUX)

  ScreenWatch::ScreenWatch() : signals(std::make_unique<Signals>()) {}

  bool ScreenWatch::IsLeft() const {
    return signals->IsLeft();
  }

  bool ScreenWatch::TakeLeaving() {
    signals->Read();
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
