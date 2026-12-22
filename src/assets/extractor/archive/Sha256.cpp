#include "assets/extractor/archive/Sha256.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ace::assets::extractor {

  namespace {

    constexpr std::size_t BLOCK_SIZE = 64;
    constexpr std::size_t ROUNDS = 64;

    // The first 32 bits of the fractional parts of the cube roots of the
    // first 64 primes (FIPS 180-4, section 4.2.2).
    constexpr std::array<std::uint32_t, ROUNDS> ROUND_CONSTANTS{
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
        0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
        0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
        0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
        0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
        0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };

    using State = std::array<std::uint32_t, 8>;

    void AddBlock(State& state, Bytes block) {
      std::array<std::uint32_t, ROUNDS> words{};
      ByteReader reader(block, "a block");
      for (std::size_t i = 0; i < 16; ++i) {
        for (int byte = 0; byte < 4; ++byte) {
          words.at(i) = words.at(i) << 8U | reader.ReadU8();
        }
      }
      for (std::size_t i = 16; i < ROUNDS; ++i) {
        const std::uint32_t a = words.at(i - 15);
        const std::uint32_t b = words.at(i - 2);
        const std::uint32_t s0 = std::rotr(a, 7) ^ std::rotr(a, 18) ^ a >> 3U;
        const std::uint32_t s1 = std::rotr(b, 17) ^ std::rotr(b, 19) ^ b >> 10U;
        words.at(i) = words.at(i - 16) + s0 + words.at(i - 7) + s1;
      }
      auto [a, b, c, d, e, f, g, h] = state;
      for (std::size_t i = 0; i < ROUNDS; ++i) {
        const std::uint32_t s1 =
            std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const std::uint32_t choice = (e & f) ^ (~e & g);
        const std::uint32_t t1 =
            h + s1 + choice + ROUND_CONSTANTS.at(i) + words.at(i);
        const std::uint32_t s0 =
            std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + s0 + majority;
      }
      const State added{a, b, c, d, e, f, g, h};
      for (std::size_t i = 0; i < state.size(); ++i) {
        state.at(i) += added.at(i);
      }
    }

  }  // namespace

  std::string Sha256(Bytes data) {
    State state{
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };
    const std::uint64_t bits = std::uint64_t{data.size()} * 8;
    Bytes rest = data;
    for (; rest.size() >= BLOCK_SIZE; rest = rest.subspan(BLOCK_SIZE)) {
      AddBlock(state, rest.first(BLOCK_SIZE));
    }
    // The end: a 1 bit, zeros, and the length in bits as 64 bits.
    std::vector<std::uint8_t> end(rest.begin(), rest.end());
    end.push_back(0x80);
    while (end.size() % BLOCK_SIZE != BLOCK_SIZE - 8) {
      end.push_back(0);
    }
    for (unsigned shift = 64; shift > 0; shift -= 8) {
      end.push_back(static_cast<std::uint8_t>(bits >> (shift - 8)));
    }
    for (Bytes left = end; !left.empty(); left = left.subspan(BLOCK_SIZE)) {
      AddBlock(state, left.first(BLOCK_SIZE));
    }

    constexpr std::string_view DIGITS = "0123456789abcdef";
    std::string text;
    for (const std::uint32_t word : state) {
      for (unsigned shift = 32; shift > 0; shift -= 4) {
        text += DIGITS.at(word >> (shift - 4) & 0xFU);
      }
    }
    return text;
  }

}  // namespace ace::assets::extractor
