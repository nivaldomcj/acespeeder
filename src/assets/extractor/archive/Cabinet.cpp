#include "assets/extractor/archive/Cabinet.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace ace::assets::extractor {

  namespace {

    constexpr std::array<std::uint8_t, 4> SIGNATURE{'M', 'S', 'C', 'F'};
    constexpr std::size_t HEADER_SIZE = 36;
    constexpr unsigned FORMAT_VERSION = 0x0103;

    // Header flags.
    constexpr unsigned HAS_PREVIOUS = 1;
    constexpr unsigned HAS_NEXT = 2;
    constexpr unsigned HAS_RESERVED = 4;

    // Kinds of packing, in the low byte; LZX has its window size above it.
    constexpr unsigned NOT_PACKED = 0;
    constexpr unsigned LZX = 3;

    // A block's checksum: its 32-bit words combined with exclusive or, the
    // last 1 to 3 bytes as a big-endian number.
    std::uint32_t Checksum(Bytes data, std::uint32_t seed) {
      std::uint32_t sum = seed;
      ByteReader reader(data, "a block");
      for (std::size_t words = data.size() / 4; words > 0; --words) {
        sum ^= reader.ReadU32();
      }
      std::uint32_t last = 0;
      for (std::size_t left = data.size() % 4; left > 0; --left) {
        last = last << 8U | reader.ReadU8();
      }
      return sum ^ last;
    }

    // The names become files in the player's folder, so only plain ones.
    bool IsPlainName(std::string_view name) {
      return !name.empty() && name.front() != '.' &&
             std::ranges::all_of(name, [](char c) {
               return c >= ' ' && c <= '~' && c != '/' && c != '\\' && c != ':';
             });
    }

    // The size of the cabinet that starts here, or 0 if none does. The
    // signature alone proves nothing: a self-extractor has it in its code
    // too. A real header has three reserved zeros, the format version and
    // a size that fits.
    std::size_t CabinetSize(Bytes data) {
      if (data.size() < HEADER_SIZE) {
        return 0;
      }
      ByteReader reader(data, "the cabinet's header");
      reader.ReadBytes(SIGNATURE.size());
      const std::uint32_t reserved1 = reader.ReadU32();
      const std::size_t size = reader.ReadU32();
      const std::uint32_t reserved2 = reader.ReadU32();
      reader.ReadU32();  // where the file list starts
      const std::uint32_t reserved3 = reader.ReadU32();
      const bool real = (reserved1 | reserved2 | reserved3) == 0 &&
                        reader.ReadU16() == FORMAT_VERSION &&
                        size >= HEADER_SIZE && size <= data.size();
      return real ? size : 0;
    }

  }  // namespace

  Cabinet Cabinet::FindIn(Bytes program) {
    auto from = program.begin();
    while (true) {
      const auto found =
          std::search(from, program.end(), SIGNATURE.begin(), SIGNATURE.end());
      if (found == program.end()) {
        throw DataError("no cabinet inside the installer");
      }
      const Bytes rest =
          program.last(static_cast<std::size_t>(program.end() - found));
      const std::size_t size = CabinetSize(rest);
      if (size != 0) {
        return Cabinet(rest.first(size));
      }
      from = found + 1;
    }
  }

  Cabinet::Cabinet(Bytes data) {
    ByteReader reader(data, "the cabinet");
    if (!std::ranges::equal(reader.ReadBytes(SIGNATURE.size()), SIGNATURE)) {
      throw DataError("not a cabinet");
    }
    reader.ReadU32();  // reserved
    if (reader.ReadU32() != data.size()) {
      throw DataError("the cabinet is cut short");
    }
    reader.ReadU32();  // reserved
    const std::size_t filesAt = reader.ReadU32();
    reader.ReadU32();  // reserved
    reader.ReadU16();  // format version
    const unsigned folderCount = reader.ReadU16();
    const unsigned fileCount = reader.ReadU16();
    const unsigned flags = reader.ReadU16();
    reader.ReadU32();  // set and place in the set
    if (folderCount != 1) {
      throw DataError("the cabinet does not have exactly one folder");
    }
    if ((flags & HAS_RESERVED) != 0) {
      throw DataError("the cabinet has reserved data, which we do not read");
    }
    // The names of the cabinets before and after this one, two each. The
    // installer names a next one that does not exist.
    for (const unsigned flag : {HAS_PREVIOUS, HAS_NEXT}) {
      if ((flags & flag) != 0) {
        reader.ReadText();
        reader.ReadText();
      }
    }
    const std::size_t blocksAt = reader.ReadU32();
    const unsigned blockCount = reader.ReadU16();
    packing = reader.ReadU16();

    reader.Seek(blocksAt);
    for (unsigned i = 0; i < blockCount; ++i) {
      const std::uint32_t checksum = reader.ReadU32();
      const Bytes sizes = reader.ReadBytes(4);
      ByteReader sizeReader(sizes, "a block's header");
      const std::size_t packedSize = sizeReader.ReadU16();
      const std::size_t size = sizeReader.ReadU16();
      const Bytes packed = reader.ReadBytes(packedSize);
      // 0 means the packer left the checksum out.
      if (checksum != 0 && Checksum(sizes, Checksum(packed, 0)) != checksum) {
        throw DataError("a block of the cabinet is damaged");
      }
      blocks.push_back({.data = packed, .unpackedSize = size});
      unpackedSize += size;
    }

    reader.Seek(filesAt);
    for (unsigned i = 0; i < fileCount; ++i) {
      File file;
      file.size = reader.ReadU32();
      file.offset = reader.ReadU32();
      if (reader.ReadU16() != 0) {
        throw DataError("a file is not whole in this cabinet");
      }
      reader.ReadBytes(6);  // date, time and attributes
      file.name = reader.ReadText();
      if (!IsPlainName(file.name)) {
        throw DataError("a file in the cabinet has a strange name");
      }
      if (file.offset > unpackedSize ||
          file.size > unpackedSize - file.offset) {
        throw DataError(file.name + " does not fit in the cabinet");
      }
      files.push_back(std::move(file));
    }
  }

  const std::vector<Cabinet::File>& Cabinet::Files() const {
    return files;
  }

  Bytes Cabinet::File::In(Bytes unpacked) const {
    return unpacked.subspan(offset, size);
  }

  const Cabinet::File& Cabinet::Find(std::string_view name) const {
    const auto file = std::ranges::find(files, name, &File::name);
    if (file == files.end()) {
      throw DataError("the cabinet has no " + std::string(name));
    }
    return *file;
  }

  std::vector<std::uint8_t> Cabinet::ReadFile(std::string_view name) const {
    const File& file = Find(name);
    const std::vector<std::uint8_t> unpacked = Unpack();
    const Bytes bytes = file.In(unpacked);
    return {bytes.begin(), bytes.end()};
  }

  std::vector<std::uint8_t> Cabinet::Unpack() const {
    const unsigned kind = packing & 0xFU;
    if (kind == LZX) {
      return UnpackLzx(static_cast<int>(unsigned{packing} >> 8U & 0x1FU),
                       blocks);
    }
    if (kind != NOT_PACKED) {
      throw DataError("the cabinet is packed in a way we do not read");
    }
    std::vector<std::uint8_t> unpacked;
    for (const PackedBlock& block : blocks) {
      if (block.data.size() != block.unpackedSize) {
        throw DataError("a block of the cabinet is damaged");
      }
      unpacked.insert(unpacked.end(), block.data.begin(), block.data.end());
    }
    return unpacked;
  }

}  // namespace ace::assets::extractor
