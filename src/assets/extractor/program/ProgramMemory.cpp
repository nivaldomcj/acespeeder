#include "assets/extractor/program/ProgramMemory.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace ace::assets::extractor {

  namespace {

    constexpr std::size_t STACK_SIZE = std::size_t{64} * 1024;
    constexpr std::uint32_t STACK_BASE = ProgramMemory::STACK_TOP - STACK_SIZE;
    // Far more than the game's program needs; a damaged size stops here.
    constexpr std::uint32_t MAX_IMAGE_SIZE = 64U * 1024 * 1024;

    // Where the size bytes at address are inside a block of memory that
    // starts at base, or false if they are not all in it.
    bool Contains(std::uint32_t base, std::size_t blockSize,
                  std::uint32_t address, std::size_t size) {
      return address >= base && size <= blockSize &&
             address - base <= blockSize - size;
    }

  }  // namespace

  ProgramMemory::ProgramMemory(Bytes program) : stack(STACK_SIZE) {
    constexpr std::array<std::uint8_t, 2> DOS_SIGNATURE{'M', 'Z'};
    constexpr std::array<std::uint8_t, 4> PE_SIGNATURE{'P', 'E', 0, 0};
    constexpr unsigned PE32 = 0x10B;

    ByteReader reader(program, "the program");
    if (!std::ranges::equal(reader.ReadBytes(2), DOS_SIGNATURE)) {
      throw DataError("not a Windows program");
    }
    reader.Seek(0x3C);
    reader.Seek(reader.ReadU32());
    if (!std::ranges::equal(reader.ReadBytes(4), PE_SIGNATURE)) {
      throw DataError("not a Windows program");
    }
    reader.ReadU16();  // processor
    const unsigned sectionCount = reader.ReadU16();
    reader.ReadBytes(12);  // date and symbols
    const std::size_t optionalSize = reader.ReadU16();
    reader.ReadU16();  // flags
    const std::size_t optionalAt = reader.Position();
    if (reader.ReadU16() != PE32) {
      throw DataError("not a 32-bit Windows program");
    }
    reader.Seek(optionalAt + 28);
    imageBase = reader.ReadU32();
    reader.Seek(optionalAt + 56);
    const std::uint32_t imageSize = reader.ReadU32();
    if (imageSize > MAX_IMAGE_SIZE || imageBase > STACK_BASE - MAX_IMAGE_SIZE) {
      throw DataError("the program's memory layout is not one we read");
    }
    image.resize(imageSize);

    reader.Seek(optionalAt + optionalSize);
    for (unsigned i = 0; i < sectionCount; ++i) {
      reader.ReadBytes(8);  // name
      const std::size_t memorySize = reader.ReadU32();
      const std::size_t address = reader.ReadU32();
      const std::size_t fileSize = reader.ReadU32();
      const std::size_t fileAt = reader.ReadU32();
      reader.ReadBytes(16);  // relocations, line numbers and flags
      // The file pads sections; memory past the section stays zero.
      const std::size_t size = std::min(memorySize, fileSize);
      ByteReader file(program, "the program");
      file.Seek(fileAt);
      const Bytes content = file.ReadBytes(size);
      if (address > image.size() || size > image.size() - address) {
        throw DataError("a section of the program is outside its memory");
      }
      std::ranges::copy(content,
                        std::span(image).subspan(address, size).begin());
    }
  }

  std::string ProgramMemory::ReadText(std::uint32_t address) const {
    std::string text;
    for (std::uint32_t at = address;; ++at) {
      const auto c = Read<char>(at);
      if (c == '\0') {
        return text;
      }
      text += c;
    }
  }

  Bytes ProgramMemory::At(std::uint32_t address, std::size_t size) const {
    if (Contains(imageBase, image.size(), address, size)) {
      return Bytes(image).subspan(address - imageBase, size);
    }
    if (Contains(STACK_BASE, stack.size(), address, size)) {
      return Bytes(stack).subspan(address - STACK_BASE, size);
    }
    throw DataError(std::format(
        "the program used memory it does not have: {:#x}", address));
  }

  std::span<std::uint8_t> ProgramMemory::At(std::uint32_t address,
                                            std::size_t size) {
    if (Contains(imageBase, image.size(), address, size)) {
      return std::span(image).subspan(address - imageBase, size);
    }
    if (Contains(STACK_BASE, stack.size(), address, size)) {
      return std::span(stack).subspan(address - STACK_BASE, size);
    }
    throw DataError(std::format(
        "the program used memory it does not have: {:#x}", address));
  }

}  // namespace ace::assets::extractor
