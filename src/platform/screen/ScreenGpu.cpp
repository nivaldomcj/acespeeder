#include "platform/screen/ScreenGpu.hpp"

#include <algorithm>
#include <cstddef>

#ifdef SDL_PLATFORM_WINDOWS
#include <d3d12.h>
#include <dxgi1_6.h>
#include <memory>
#elif defined(SDL_PLATFORM_LINUX)
#include <filesystem>
#include <fstream>
#include <regex>
#include <system_error>
#endif

namespace ace::platform {

#ifdef SDL_PLATFORM_WINDOWS
  namespace {

    struct Release {
      void operator()(IUnknown* object) const {
        object->Release();
      }
    };

    template <typename T>
    using Held = std::unique_ptr<T, Release>;

    GpuId IdOf(IDXGIAdapter1& adapter) {
      DXGI_ADAPTER_DESC1 description{};
      adapter.GetDesc1(&description);
      const LUID luid = description.AdapterLuid;
      return (static_cast<GpuId>(static_cast<std::uint32_t>(luid.HighPart))
              << 32U) |
             luid.LowPart;
    }

    // The first adapter by this preference, as SDL takes it; none if there
    // is none.
    Held<IDXGIAdapter1> Preferred(IDXGIFactory6& factory,
                                  DXGI_GPU_PREFERENCE preference) {
      IDXGIAdapter1* adapter = nullptr;
      if (FAILED(factory.EnumAdapterByGpuPreference(0, preference,
                                                    IID_PPV_ARGS(&adapter)))) {
        return nullptr;
      }
      return Held<IDXGIAdapter1>(adapter);
    }

    std::optional<GpuId> IdOf(const Held<IDXGIAdapter1>& adapter) {
      return adapter ? std::optional(IdOf(*adapter)) : std::nullopt;
    }

    // Whether SDL's Direct3D 12 can draw the game there: what it asks of
    // the adapter it takes by default before it picks Direct3D 12 (feature
    // level 11_0, binding tier 2, shader model 6 for the game's DXIL). It
    // takes the low-power one unchecked, and doesn't fall back. Original
    // SDL 3.4: D3D12_PrepareDriver. Loaded as SDL loads it.
    bool CanDraw(IDXGIAdapter1& adapter) {
      SDL_SharedObject* const library = SDL_LoadObject("d3d12.dll");
      if (library == nullptr) {
        return false;
      }
      const auto create = reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(
          SDL_LoadFunction(library, "D3D12CreateDevice"));
      ID3D12Device* device = nullptr;
      bool canDraw = false;
      if (create != nullptr &&
          SUCCEEDED(create(&adapter, D3D_FEATURE_LEVEL_11_0,
                           IID_PPV_ARGS(&device)))) {
        const Held<ID3D12Device> held(device);
        D3D12_FEATURE_DATA_D3D12_OPTIONS options{};
        D3D12_FEATURE_DATA_SHADER_MODEL shaderModel{
            .HighestShaderModel = D3D_SHADER_MODEL_6_0,
        };
        canDraw =
            SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS,
                                                  &options, sizeof(options))) &&
            options.ResourceBindingTier >= D3D12_RESOURCE_BINDING_TIER_2 &&
            SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,
                                                  &shaderModel,
                                                  sizeof(shaderModel))) &&
            shaderModel.HighestShaderModel >= D3D_SHADER_MODEL_6_0;
      }
      SDL_UnloadObject(library);
      return canDraw;
    }

    // The adapter that has the monitor among its outputs. On a laptop with
    // two, the strong one has none of its own screens.
    std::optional<GpuId> Driving(IDXGIFactory6& factory, HMONITOR monitor) {
      IDXGIAdapter1* adapter = nullptr;
      for (UINT a = 0; SUCCEEDED(factory.EnumAdapters1(a, &adapter)); ++a) {
        const Held<IDXGIAdapter1> heldAdapter(adapter);
        IDXGIOutput* output = nullptr;
        for (UINT o = 0; SUCCEEDED(adapter->EnumOutputs(o, &output)); ++o) {
          const Held<IDXGIOutput> heldOutput(output);
          DXGI_OUTPUT_DESC description{};
          if (SUCCEEDED(output->GetDesc(&description)) &&
              description.Monitor == monitor) {
            return IdOf(*adapter);
          }
        }
      }
      return std::nullopt;
    }

  }  // namespace
#endif

#ifdef SDL_PLATFORM_LINUX
  namespace {

    std::string FirstLine(const std::filesystem::path& file) {
      std::ifstream in(file);
      std::string line;
      std::getline(in, line);
      return line;
    }

    // The cards with a PCI device, and what each of their outputs lights.
    std::vector<DrmCard> ListCards() {
      namespace fs = std::filesystem;
      const fs::path drm = "/sys/class/drm";
      static const std::regex CARD("card[0-9]+");
      static const std::regex PANEL("card[0-9]+-(eDP|LVDS|DSI)-.*");
      std::vector<DrmCard> cards;
      std::error_code error;
      for (const fs::directory_entry& card :
           fs::directory_iterator(drm, error)) {
        const std::string name = card.path().filename().string();
        const fs::path device = fs::canonical(card.path() / "device", error);
        if (!std::regex_match(name, CARD) || error ||
            fs::canonical(device / "subsystem", error).filename() != "pci") {
          continue;
        }
        DrmCard found{.pci = device.filename().string()};
        for (const fs::directory_entry& output :
             fs::directory_iterator(drm, error)) {
          const std::string outputName = output.path().filename().string();
          if (!outputName.starts_with(name + "-") ||
              FirstLine(output.path() / "status") != "connected" ||
              FirstLine(output.path() / "enabled") != "enabled") {
            continue;
          }
          found.hasScreen = true;
          found.hasPanel =
              found.hasPanel || std::regex_match(outputName, PANEL);
        }
        cards.push_back(found);
      }
      return cards;
    }

  }  // namespace
#endif

  GpuChoice ChoiceAmong(const std::vector<DrmCard>& cards) {
    // The only card that passes the test, by its place among them, from 1.
    const auto only = [&cards](const auto& test) -> std::optional<GpuId> {
      if (std::ranges::count_if(cards, test) != 1) {
        return std::nullopt;
      }
      return static_cast<GpuId>(std::ranges::find_if(cards, test) -
                                cards.begin()) +
             1;
    };
    GpuChoice choice;
    choice.screens = only(&DrmCard::hasPanel);
    if (!choice.screens) {
      choice.screens = only(&DrmCard::hasScreen);
    }
    // 0000:00:02.0: domain, bus, device and function.
    const auto isOnRoot = [](const DrmCard& card) {
      constexpr std::size_t BUS = 5;
      return card.pci.compare(BUS, 3, "00:") == 0;
    };
    const auto isElsewhere = [&isOnRoot](const DrmCard& card) {
      return !isOnRoot(card);
    };
    if (cards.size() == 2 && only(isOnRoot) && only(isElsewhere)) {
      choice.lowPower = only(isOnRoot);
      choice.highPerformance = only(isElsewhere);
    }
    return choice;
  }

  bool PrefersLowPower(const GpuChoice& choice) {
    return choice.screens && choice.highPerformance &&
           choice.lowPower == choice.screens &&
           choice.highPerformance != choice.screens;
  }

#ifdef SDL_PLATFORM_WINDOWS
  GpuChoice GpuChoiceFor(SDL_DisplayID display) {
    auto* const monitor = static_cast<HMONITOR>(SDL_GetPointerProperty(
        SDL_GetDisplayProperties(display),
        SDL_PROP_DISPLAY_WINDOWS_HMONITOR_POINTER, nullptr));
    IDXGIFactory6* factory = nullptr;
    if (monitor == nullptr ||
        FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
      return {};
    }
    const Held<IDXGIFactory6> held(factory);
    const Held<IDXGIAdapter1> lowPower =
        Preferred(*factory, DXGI_GPU_PREFERENCE_MINIMUM_POWER);
    GpuChoice choice{
        .screens = Driving(*factory, monitor),
        .lowPower = IdOf(lowPower),
        .highPerformance =
            IdOf(Preferred(*factory, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE)),
    };
    // Only where it would be asked for: it takes a device of its own.
    if (PrefersLowPower(choice) && !CanDraw(*lowPower)) {
      SDL_Log(
          "The graphics processor that drives the screen can't draw the "
          "game; the stronger one does");
      choice.lowPower.reset();
    }
    return choice;
  }
#elif defined(SDL_PLATFORM_LINUX)
  GpuChoice GpuChoiceFor(SDL_DisplayID /*display*/) {
    // The player's own choice of a processor wins: Mesa's and NVIDIA's.
    const char* const prime = SDL_getenv("DRI_PRIME");
    const char* const offload = SDL_getenv("__NV_PRIME_RENDER_OFFLOAD");
    if ((prime != nullptr && *prime != '\0' && SDL_strcmp(prime, "0") != 0) ||
        (offload != nullptr && SDL_strcmp(offload, "1") == 0)) {
      return {};
    }
    try {
      return ChoiceAmong(ListCards());
    } catch (const std::filesystem::filesystem_error& error) {
      SDL_Log("The graphics cards can't be listed: %s", error.what());
      return {};
    }
  }
#else
  GpuChoice GpuChoiceFor(SDL_DisplayID /*display*/) {
    return {};
  }
#endif

}  // namespace ace::platform
