#include "platform/screen/ScreenWatch.hpp"

#include <SDL3/SDL_platform_defines.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#ifdef SDL_PLATFORM_WINDOWS
#include <windows.h>
#include <wtsapi32.h>
#elif defined(SDL_PLATFORM_LINUX)
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <dbus/dbus.h>
#include <format>
#include <signal.h>
#include <string>
#include <thread>
#include <unistd.h>
#endif

using ace::platform::ScreenWatch;

#ifdef SDL_PLATFORM_LINUX

namespace {

  std::string BusAddress() {
    return std::format("unix:path=/tmp/ace-tests-{}.bus", getpid());
  }

  // The library asks for the addresses only once, and SDL may be the first
  // to make it: so before any test they are the ones of the tests' own bus,
  // and nothing reaches the buses of the person who runs them.
  class OwnBusOnly : public Catch::EventListenerBase {
  public:
    using EventListenerBase::EventListenerBase;

    void testRunStarting(const Catch::TestRunInfo& /*run*/) override {
      setenv("DBUS_SESSION_BUS_ADDRESS", BusAddress().c_str(), 1);
      setenv("DBUS_SYSTEM_BUS_ADDRESS", BusAddress().c_str(), 1);
    }
  };

  // A D-Bus of the tests' own, which stands for both that a desktop has.
  class TestBus {
  public:
    TestBus() {
      const std::string start = std::format(
          "dbus-daemon --session --fork --print-pid=1 --address={} 2>/dev/null",
          BusAddress());
      FILE* const daemon = popen(start.c_str(), "r");
      std::array<char, 64> line{};
      if (daemon != nullptr) {
        if (std::fgets(line.data(), line.size(), daemon) != nullptr) {
          process = std::atoi(line.data());
        }
        pclose(daemon);
      }
      if (process != 0) {
        bus = dbus_bus_get_private(DBUS_BUS_SESSION, nullptr);
      }
    }

    ~TestBus() {
      if (bus != nullptr) {
        dbus_connection_close(bus);
        dbus_connection_unref(bus);
        kill(process, SIGTERM);
      }
    }

    TestBus(const TestBus&) = delete;
    TestBus& operator=(const TestBus&) = delete;
    TestBus(TestBus&&) = delete;
    TestBus& operator=(TestBus&&) = delete;

    [[nodiscard]] bool IsThere() const {
      return bus != nullptr;
    }

    void Say(const char* interface, const char* member, bool isSo) {
      DBusMessage* const message =
          dbus_message_new_signal("/ace/tests", interface, member);
      const dbus_bool_t value = isSo ? TRUE : FALSE;
      dbus_message_append_args(message, DBUS_TYPE_BOOLEAN, &value,
                               DBUS_TYPE_INVALID);
      dbus_connection_send(bus, message, nullptr);
      dbus_connection_flush(bus);
      dbus_message_unref(message);
    }

  private:
    DBusConnection* bus = nullptr;
    pid_t process = 0;
  };

  TestBus& Bus() {
    static TestBus bus;
    return bus;
  }

  // Reads the news until the screen is left, or isn't any more.
  bool Becomes(ScreenWatch& watch, bool isLeft) {
    for (int i = 0; i < 400 && watch.IsLeft() != isLeft; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      watch.TakeLeaving();
    }
    return watch.IsLeft() == isLeft;
  }

}  // namespace

CATCH_REGISTER_LISTENER(OwnBusOnly)

TEST_CASE("a screen that a Linux desktop locks is left until it is unlocked") {
  if (!Bus().IsThere()) {
    SKIP("needs dbus-daemon");
  }
  ScreenWatch watch;
  for (const char* const desktop :
       {"org.freedesktop.ScreenSaver", "org.gnome.ScreenSaver",
        "org.cinnamon.ScreenSaver", "org.mate.ScreenSaver",
        "org.xfce.ScreenSaver"}) {
    CAPTURE(desktop);
    Bus().Say(desktop, "ActiveChanged", true);
    CHECK(Becomes(watch, true));
    Bus().Say(desktop, "ActiveChanged", false);
    CHECK(Becomes(watch, false));
  }
}

TEST_CASE("a sleeping Linux computer is left until it wakes and is unlocked") {
  if (!Bus().IsThere()) {
    SKIP("needs dbus-daemon");
  }
  ScreenWatch watch;
  Bus().Say("org.freedesktop.login1.Manager", "PrepareForSleep", true);
  CHECK(Becomes(watch, true));
  Bus().Say("org.gnome.ScreenSaver", "ActiveChanged", true);
  Bus().Say("org.freedesktop.login1.Manager", "PrepareForSleep", false);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  watch.TakeLeaving();
  CHECK(watch.IsLeft());
  Bus().Say("org.gnome.ScreenSaver", "ActiveChanged", false);
  CHECK(Becomes(watch, false));
}

TEST_CASE("a Linux screen left for a moment only is noticed, and once") {
  if (!Bus().IsThere()) {
    SKIP("needs dbus-daemon");
  }
  ScreenWatch watch;
  Bus().Say("org.freedesktop.login1.Manager", "PrepareForSleep", true);
  Bus().Say("org.freedesktop.login1.Manager", "PrepareForSleep", false);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  CHECK(watch.TakeLeaving());
  CHECK_FALSE(watch.IsLeft());
  CHECK_FALSE(watch.TakeLeaving());
}

TEST_CASE("other news on D-Bus changes nothing") {
  if (!Bus().IsThere()) {
    SKIP("needs dbus-daemon");
  }
  ScreenWatch watch;
  Bus().Say("org.gnome.ScreenSaver", "WakeUpScreen", true);
  Bus().Say("org.freedesktop.login1.Manager", "PrepareForShutdown", true);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  CHECK_FALSE(watch.TakeLeaving());
  CHECK_FALSE(watch.IsLeft());
}

#endif

TEST_CASE("the player is at the screen when the game starts") {
#ifdef SDL_PLATFORM_LINUX
  Bus();
#endif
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
