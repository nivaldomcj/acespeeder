#pragma once

#include "assets/extractor/archive/LzxDecoder.hpp"
#include "assets/files/ByteReader.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets::extractor {

  // A Microsoft Cabinet file with one folder (one packed stream that holds
  // all its files), the kind the game's installer carries. Reads from the
  // bytes it is given, which must outlive it.
  class Cabinet {
  public:
    struct File {
      std::string name;
      std::size_t size = 0;
      // Where the file starts in the unpacked folder.
      std::size_t offset = 0;

      // The file's bytes in the unpacked folder.
      [[nodiscard]] Bytes In(Bytes unpacked) const;
    };

    // Finds the cabinet inside a self-extracting program. Throws DataError
    // if there is none.
    static Cabinet FindIn(Bytes program);

    // Reads the header, the file list and the list of packed blocks, and
    // checks each block's checksum. Throws DataError when something is
    // damaged or of a kind we don't read.
    explicit Cabinet(Bytes data);

    [[nodiscard]] const std::vector<File>& Files() const;

    // Throws DataError when there is no file of this name.
    [[nodiscard]] const File& Find(std::string_view name) const;

    // Unpacks the folder: every file's bytes, back to back.
    [[nodiscard]] std::vector<std::uint8_t> Unpack() const;

    // One file's bytes. It unpacks the whole folder each time.
    [[nodiscard]] std::vector<std::uint8_t> ReadFile(
        std::string_view name) const;

  private:
    std::vector<File> files;
    std::vector<PackedBlock> blocks;
    std::size_t unpackedSize = 0;
    std::uint16_t packing = 0;
  };

}  // namespace ace::assets::extractor
