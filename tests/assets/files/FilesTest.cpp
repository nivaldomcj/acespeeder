#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>
#include <memory>

using namespace ace::assets;

namespace {

  // As an app brings them along on Android.
  class FakePackage : public Package {
  public:
    [[nodiscard]] bool Has(const std::string& name) const override {
      return files.contains(name);
    }

    [[nodiscard]] std::optional<std::string> Read(
        const std::string& name) const override {
      return Has(name) ? std::optional(files.at(name)) : std::nullopt;
    }

    [[nodiscard]] std::optional<std::vector<std::string>> NamesIn(
        const std::string& folder) const override {
      std::vector<std::string> names;
      for (const auto& [name, content] : files) {
        if (name.starts_with(folder + "/")) {
          names.push_back(name.substr(folder.size() + 1));
        }
      }
      return names.empty() ? std::nullopt : std::optional(names);
    }

  private:
    std::map<std::string, std::string> files{
        {"data/manifest.txt", "state finished"},
        {"data/textures/road.bmp", std::string("B\0M", 3)},
        {"data/textures/wall.bmp", ""},
    };
  };

  // The disk alone again at the end.
  class Mounted {
  public:
    Mounted() {
      Mount("data", std::make_shared<FakePackage>());
    }
    ~Mounted() {
      Mount({}, nullptr);
    }
    Mounted(const Mounted&) = delete;
    Mounted& operator=(const Mounted&) = delete;
    Mounted(Mounted&&) = delete;
    Mounted& operator=(Mounted&&) = delete;
  };

}  // namespace

TEST_CASE("files inside an app are read like those of a folder") {
  const Mounted mounted;
  const std::filesystem::path data = "data";
  CHECK(Exists(data / "manifest.txt"));
  CHECK_FALSE(Exists(data / "gone.txt"));
  CHECK(ReadTextFile(data / "manifest.txt") == "state finished");
  CHECK(ReadFile(data / "textures" / "road.bmp") ==
        std::vector<std::uint8_t>{'B', 0, 'M'});
  CHECK(FilesIn(data / "textures") ==
        std::vector<std::filesystem::path>{data / "textures" / "road.bmp",
                                           data / "textures" / "wall.bmp"});
  CHECK_THROWS_AS(ReadFile(data / "gone.txt"), DataError);
  CHECK_THROWS_AS(FilesIn(data / "gone"), DataError);
}

TEST_CASE("files beside an app's inside are still the system's") {
  const ace::tests::TemporaryFolder folder("files");
  WriteFile(folder.Path() / "data", "on the disk");
  WriteFile(folder.Path() / "data2", "too");
  const Mounted mounted;
  CHECK(ReadTextFile(folder.Path() / "data") == "on the disk");
  CHECK(Exists(folder.Path() / "data2"));
  CHECK_FALSE(Exists("data2"));
  CHECK(FilesIn(folder.Path()).size() == 2);
  CHECK_THROWS_AS(FilesIn(folder.Path() / "gone"), DataError);
}
