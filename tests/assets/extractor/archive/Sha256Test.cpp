#include "assets/extractor/archive/Sha256.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

using ace::assets::extractor::Sha256;

namespace {

  std::vector<std::uint8_t> ToBytes(std::string_view text) {
    return {text.begin(), text.end()};
  }

}  // namespace

TEST_CASE("SHA-256 gives the standard's examples") {
  CHECK(Sha256({}) ==
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(Sha256(ToBytes("abc")) ==
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  // 56 bytes: the length no longer fits in the same block.
  CHECK(Sha256(ToBytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmn"
                       "lmnomnopnopq")) ==
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  CHECK(Sha256(std::vector<std::uint8_t>(1'000'000, 'a')) ==
        "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}
