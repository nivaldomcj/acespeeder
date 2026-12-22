#include "assets/extractor/archive/LzxDecoder.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <string>
#include <utility>

namespace ace::assets::extractor {

  namespace {

    constexpr std::size_t CHUNK_SIZE = 32768;
    constexpr std::size_t MIN_MATCH = 2;
    constexpr std::size_t LITERALS = 256;
    constexpr std::size_t LENGTH_HEADERS = 8;
    constexpr std::size_t LENGTH_SYMBOLS = 249;
    constexpr std::size_t PRETREE_SYMBOLS = 20;
    constexpr std::size_t ALIGNED_SYMBOLS = 8;
    constexpr unsigned MAX_CODE_LENGTH = 16;

    [[noreturn]] void Fail(const char* why) {
      throw DataError(std::string("the packed data is damaged: ") + why);
    }

    // The packed bits of one data block: 16-bit little-endian words, read
    // from the highest bit down.
    class BitReader {
    public:
      explicit BitReader(Bytes data) : data(data) {}

      // The next 16 bits without moving on; zeros past the end.
      std::uint32_t Peek16() {
        Fill();
        return static_cast<std::uint32_t>(buffer >> (available - 16)) & 0xFFFFU;
      }

      void Skip(unsigned count) {
        Fill();
        available -= count;
        used += count;
        if (used > data.size() * 8) {
          Fail("it ends too early");
        }
      }

      // count is at most 16.
      std::uint32_t Read(unsigned count) {
        if (count == 0) {
          return 0;
        }
        const std::uint32_t bits = Peek16() >> (16 - count);
        Skip(count);
        return bits;
      }

      // Skips to the next 16-bit boundary; a whole word when on one
      // already, as before the body of an unpacked block.
      void SkipToWord() {
        Skip(16 - static_cast<unsigned>(used % 16));
      }

      // Whole bytes; only on a 16-bit boundary.
      Bytes ReadBytes(std::size_t count) {
        const std::size_t start = used / 8;
        if (count > data.size() - start) {
          Fail("it ends too early");
        }
        used += count * 8;
        next = start + count;
        buffer = 0;
        available = 0;
        return data.subspan(start, count);
      }

      [[nodiscard]] bool AtEnd() const {
        return used >= data.size() * 8;
      }

    private:
      void Fill() {
        while (available < 16) {
          buffer = buffer << 16U | ByteAt(next + 1) << 8U | ByteAt(next);
          available += 16;
          next += 2;
        }
      }

      [[nodiscard]] std::uint32_t ByteAt(std::size_t at) const {
        return at < data.size() ? data.subspan(at).front() : 0U;
      }

      Bytes data;
      std::size_t next = 0;
      std::uint64_t buffer = 0;
      unsigned available = 0;
      std::size_t used = 0;
    };

    // A canonical Huffman code: shorter codes first, then symbol order.
    class HuffmanTree {
    public:
      // lengths holds each symbol's code length, 0 for an unused symbol.
      void Build(std::span<const std::uint8_t> lengths) {
        std::array<std::uint32_t, MAX_CODE_LENGTH + 1> counts{};
        for (const std::uint8_t length : lengths) {
          ++counts.at(length);
        }
        counts.front() = 0;
        std::uint32_t code = 0;
        std::uint32_t index = 0;
        for (unsigned length = 1; length <= MAX_CODE_LENGTH; ++length) {
          firstCode.at(length) = code;
          firstIndex.at(length) = index;
          code += counts.at(length);
          index += counts.at(length);
          if (code > 1U << length) {
            Fail("a code table has too many codes");
          }
          // The end of this length's codes, as 16 bits.
          limit.at(length) = code << (MAX_CODE_LENGTH - length);
          code <<= 1U;
        }
        symbols.assign(index, 0);
        std::array<std::uint32_t, MAX_CODE_LENGTH + 1> slot = firstIndex;
        std::uint16_t symbol = 0;
        for (const std::uint8_t length : lengths) {
          if (length != 0) {
            symbols.at(slot.at(length)++) = symbol;
          }
          ++symbol;
        }
      }

      std::size_t Decode(BitReader& bits) const {
        const std::uint32_t next = bits.Peek16();
        for (unsigned length = 1; length <= MAX_CODE_LENGTH; ++length) {
          if (next < limit.at(length)) {
            bits.Skip(length);
            const std::uint32_t code = next >> (MAX_CODE_LENGTH - length);
            return symbols.at(firstIndex.at(length) + code -
                              firstCode.at(length));
          }
        }
        Fail("a code is not in its table");
      }

    private:
      std::array<std::uint32_t, MAX_CODE_LENGTH + 1> firstCode{};
      std::array<std::uint32_t, MAX_CODE_LENGTH + 1> firstIndex{};
      std::array<std::uint32_t, MAX_CODE_LENGTH + 1> limit{};
      std::vector<std::uint16_t> symbols;
    };

    // A match's distance is given as a slot (a range of distances) and the
    // place inside it, in this many extra bits.
    constexpr unsigned ExtraBits(std::size_t slot) {
      if (slot < 4) {
        return 0;
      }
      return std::min(static_cast<unsigned>(slot / 2 - 1), 17U);
    }

    // The number of slots that cover a window of this many bits.
    constexpr std::size_t SlotCount(int windowBits) {
      const std::size_t window = std::size_t{1}
                                 << static_cast<unsigned>(windowBits);
      std::size_t slot = 0;
      for (std::size_t base = 0; base < window; ++slot) {
        base += std::size_t{1} << ExtraBits(slot);
      }
      return slot;
    }
    static_assert(SlotCount(15) == 30);
    static_assert(SlotCount(20) == 42);
    static_assert(SlotCount(21) == 50);

    class LzxDecoder {
    public:
      LzxDecoder(int windowBits, std::size_t unpackedSize)
          : windowSize(std::size_t{1} << static_cast<unsigned>(windowBits)),
            mainLengths(LITERALS + SlotCount(windowBits) * LENGTH_HEADERS) {
        output.reserve(unpackedSize);
        std::size_t base = 0;
        for (std::size_t slot = 0; slot < SlotCount(windowBits); ++slot) {
          slotBase.push_back(base);
          base += std::size_t{1} << ExtraBits(slot);
        }
      }

      void AddBlock(const PackedBlock& packed) {
        BitReader bits(packed.data);
        if (output.empty()) {
          ReadHeader(bits);
        }
        const std::size_t end = output.size() + packed.unpackedSize;
        while (output.size() < end) {
          if (blockLeft == 0) {
            StartBlock(bits);
          }
          const std::size_t count = std::min(blockLeft, end - output.size());
          if (blockType == BlockType::UNPACKED) {
            CopyBytes(bits, count);
          } else {
            UnpackSymbols(bits, output.size() + count);
          }
          blockLeft -= count;
        }
      }

      // The finished data, with the x86 calls put back.
      std::vector<std::uint8_t> Finish() {
        if (callTargetSize != 0) {
          RestoreCalls();
        }
        return std::move(output);
      }

    private:
      enum class BlockType : std::uint8_t {
        VERBATIM = 1,
        ALIGNED = 2,
        UNPACKED = 3,
      };

      void ReadHeader(BitReader& bits) {
        if (bits.Read(1) != 0) {
          const std::uint32_t high = bits.Read(16);
          callTargetSize = high << 16U | bits.Read(16);
        }
      }

      void StartBlock(BitReader& bits) {
        const std::uint32_t type = bits.Read(3);
        const std::size_t high = bits.Read(16);
        blockLeft = high << 8U | bits.Read(8);
        if (type < 1 || type > 3 || blockLeft == 0) {
          Fail("a block of an unknown kind");
        }
        blockType = static_cast<BlockType>(type);
        if (blockType == BlockType::UNPACKED) {
          oddSize = blockLeft % 2 != 0;
          bits.SkipToWord();
          ByteReader header(bits.ReadBytes(12), "the packed data");
          for (std::size_t& distance : recent) {
            distance = header.ReadU32();
          }
          return;
        }
        if (blockType == BlockType::ALIGNED) {
          std::array<std::uint8_t, ALIGNED_SYMBOLS> lengths{};
          for (std::uint8_t& length : lengths) {
            length = static_cast<std::uint8_t>(bits.Read(3));
          }
          alignedTree.Build(lengths);
        }
        const std::span<std::uint8_t> main(mainLengths);
        ReadLengths(bits, main.first(LITERALS));
        ReadLengths(bits, main.subspan(LITERALS));
        mainTree.Build(mainLengths);
        ReadLengths(bits, lengthLengths);
        lengthTree.Build(lengthLengths);
      }

      // Code lengths are stored as changes from the previous block's, with
      // their own small code in front.
      static void ReadLengths(BitReader& bits,
                              std::span<std::uint8_t> lengths) {
        std::array<std::uint8_t, PRETREE_SYMBOLS> preLengths{};
        for (std::uint8_t& length : preLengths) {
          length = static_cast<std::uint8_t>(bits.Read(4));
        }
        HuffmanTree pretree;
        pretree.Build(preLengths);

        const auto changed = [](std::uint8_t old, std::size_t symbol) {
          if (symbol > MAX_CODE_LENGTH) {
            Fail("a code length is out of range");
          }
          return static_cast<std::uint8_t>(
              (old + (MAX_CODE_LENGTH + 1) - symbol) % (MAX_CODE_LENGTH + 1));
        };
        std::span<std::uint8_t> left = lengths;
        while (!left.empty()) {
          const std::size_t symbol = pretree.Decode(bits);
          std::size_t run = 1;
          std::uint8_t value = 0;
          if (symbol == 17) {
            run = 4 + bits.Read(4);
          } else if (symbol == 18) {
            run = 20 + bits.Read(5);
          } else if (symbol == 19) {
            run = 4 + bits.Read(1);
            value = changed(left.front(), pretree.Decode(bits));
          } else {
            value = changed(left.front(), symbol);
          }
          if (run > left.size()) {
            Fail("a run of code lengths is too long");
          }
          std::ranges::fill(left.first(run), value);
          left = left.subspan(run);
        }
      }

      void CopyBytes(BitReader& bits, std::size_t count) {
        const Bytes bytes = bits.ReadBytes(count);
        output.insert(output.end(), bytes.begin(), bytes.end());
        // A block of odd size ends with a filler byte, so that the next
        // one starts on a word.
        if (count == blockLeft && oddSize && !bits.AtEnd()) {
          bits.ReadBytes(1);
        }
      }

      void UnpackSymbols(BitReader& bits, std::size_t end) {
        while (output.size() < end) {
          const std::size_t symbol = mainTree.Decode(bits);
          if (symbol < LITERALS) {
            output.push_back(static_cast<std::uint8_t>(symbol));
            continue;
          }
          std::size_t length = (symbol - LITERALS) % LENGTH_HEADERS;
          if (length == LENGTH_HEADERS - 1) {
            length += lengthTree.Decode(bits);
          }
          length += MIN_MATCH;
          const std::size_t distance =
              ReadDistance(bits, (symbol - LITERALS) / LENGTH_HEADERS);
          if (distance == 0 || distance > output.size() ||
              distance > windowSize) {
            Fail("a match starts before the data");
          }
          if (length > end - output.size()) {
            Fail("a match runs past its block");
          }
          // Byte by byte: a match may overlap what it is writing.
          for (std::size_t i = 0; i < length; ++i) {
            output.push_back(output.at(output.size() - distance));
          }
        }
      }

      // Slots 0 to 2 repeat one of the three latest distances.
      std::size_t ReadDistance(BitReader& bits, std::size_t slot) {
        if (slot < recent.size()) {
          std::swap(recent.front(), recent.at(slot));
          return recent.front();
        }
        const unsigned extra = ExtraBits(slot);
        std::size_t place = 0;
        if (blockType == BlockType::ALIGNED && extra >= 3) {
          place = ReadWide(bits, extra - 3) << 3U;
          place += alignedTree.Decode(bits);
        } else {
          place = ReadWide(bits, extra);
        }
        recent = {slotBase.at(slot) + place - 2, recent.at(0), recent.at(1)};
        return recent.front();
      }

      // Up to 17 bits.
      static std::size_t ReadWide(BitReader& bits, unsigned count) {
        if (count <= 16) {
          return bits.Read(count);
        }
        const std::size_t high = bits.Read(count - 16);
        return high << 16U | bits.Read(16);
      }

      // The packer rewrote the target of each x86 CALL (E8) from relative
      // to absolute, so that calls to one function pack better. It worked
      // on chunks of 32 KiB, left the last 10 bytes of each alone and
      // stopped after 32,768 chunks.
      void RestoreCalls() {
        constexpr std::size_t CALL = 0xE8;
        constexpr std::size_t UNTOUCHED = 10;
        constexpr std::size_t LAST_CHUNK = 32768;
        const std::size_t size =
            std::min(output.size(), LAST_CHUNK * CHUNK_SIZE);
        for (std::size_t start = 0; start < size; start += CHUNK_SIZE) {
          const std::size_t end = std::min(start + CHUNK_SIZE, output.size());
          std::size_t at = start;
          while (at + UNTOUCHED < end) {
            if (output.at(at) == CALL) {
              RestoreCall(at);
              at += 5;
            } else {
              ++at;
            }
          }
        }
      }

      void RestoreCall(std::size_t at) {
        const std::span<std::uint8_t> target =
            std::span(output).subspan(at + 1, 4);
        const auto here = static_cast<std::int32_t>(at);
        const auto fileSize = static_cast<std::int32_t>(callTargetSize);
        const auto absolute =
            static_cast<std::int32_t>(ByteReader(target, "a call").ReadU32());
        if (absolute < -here || absolute >= fileSize) {
          return;
        }
        auto relative = static_cast<std::uint32_t>(
            absolute >= 0 ? absolute - here : absolute + fileSize);
        for (std::uint8_t& byte : target) {
          byte = static_cast<std::uint8_t>(relative);
          relative >>= 8U;
        }
      }

      std::size_t windowSize;
      std::vector<std::uint8_t> output;
      std::vector<std::size_t> slotBase;
      // The unpacked size the call targets were made absolute with; 0 when
      // the calls were left alone.
      std::uint32_t callTargetSize = 0;

      BlockType blockType = BlockType::VERBATIM;
      std::size_t blockLeft = 0;
      bool oddSize = false;
      std::array<std::size_t, 3> recent{1, 1, 1};
      std::vector<std::uint8_t> mainLengths;
      std::array<std::uint8_t, LENGTH_SYMBOLS> lengthLengths{};
      HuffmanTree mainTree;
      HuffmanTree lengthTree;
      HuffmanTree alignedTree;
    };

  }  // namespace

  std::vector<std::uint8_t> UnpackLzx(int windowBits,
                                      std::span<const PackedBlock> blocks) {
    constexpr int MIN_WINDOW_BITS = 15;
    constexpr int MAX_WINDOW_BITS = 21;
    if (windowBits < MIN_WINDOW_BITS || windowBits > MAX_WINDOW_BITS) {
      Fail("its window size is out of range");
    }
    const std::size_t size =
        std::accumulate(blocks.begin(), blocks.end(), std::size_t{0},
                        [](std::size_t sum, const PackedBlock& block) {
                          return sum + block.unpackedSize;
                        });
    LzxDecoder decoder(windowBits, size);
    for (const PackedBlock& block : blocks) {
      decoder.AddBlock(block);
    }
    return decoder.Finish();
  }

}  // namespace ace::assets::extractor
