#include "keyset.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <stdexcept>
#include <string>

namespace lil::bench {
namespace {

void readExact(std::istream& input, unsigned char* bytes, std::size_t size) {
    if (!input.read(reinterpret_cast<char*>(bytes), static_cast<std::streamsize>(size))) {
        throw std::runtime_error("Incomplete SOSD data");
    }
}

std::uint64_t decodeLittleEndian(const unsigned char* bytes, std::size_t width) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < width; ++i) {
        value |= std::uint64_t{bytes[i]} << (8 * i);
    }
    return value;
}

} // namespace

Keyset loadSosd(const std::filesystem::path& path, KeyWidth width, std::size_t limit, SosdStats* stats, SosdMode mode) {
    if (limit == 0 || (width != KeyWidth::UINT32 && width != KeyWidth::UINT64)) {
        throw std::invalid_argument("Expected a positive SOSD key limit and a 32-bit or 64-bit format");
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        throw std::runtime_error("Cannot open SOSD file: " + path.string());
    }
    const std::streamoff fileSize = input.tellg();
    if (fileSize < 8) {
        throw std::runtime_error("Missing or incomplete SOSD header");
    }
    input.seekg(0);
    static_assert(detail::SOSD_BLOCK_BYTES >= 8 && detail::SOSD_BLOCK_BYTES % 8 == 0);
    std::array<unsigned char, detail::SOSD_BLOCK_BYTES> buffer;
    readExact(input, buffer.data(), 8);
    const auto count = decodeLittleEndian(buffer.data(), 8);
    const auto bytesPerKey = static_cast<std::size_t>(width);
    const auto payload = static_cast<std::uint64_t>(fileSize - 8);
    if (count == 0 || payload % bytesPerKey != 0 || payload / bytesPerKey != count) {
        throw std::runtime_error("SOSD file size or key count does not match the selected format");
    }
    if (mode != SosdMode::PREFIX && count != limit) {
        throw std::runtime_error("Expected exactly " + std::to_string(limit) + " SOSD records, got " +
                                 std::to_string(count));
    }

    Keyset keys;
    keys.reserve(std::min<std::uint64_t>(count, limit));
    std::uint64_t processed = 0;
    while (processed < count && keys.size() < limit) {
        const auto size = std::min<std::uint64_t>((count - processed) * bytesPerKey, buffer.size());
        readExact(input, buffer.data(), size);
        for (std::size_t offset = 0; offset < size; offset += bytesPerKey) {
            const Key key = decodeLittleEndian(buffer.data() + offset, bytesPerKey);
            ++processed;
            if (!keys.empty() && key <= keys.back()) {
                if (key < keys.back()) {
                    throw std::runtime_error("SOSD keys must be sorted");
                }
                if (mode == SosdMode::FULL) {
                    throw std::runtime_error("Duplicate SOSD key at record " + std::to_string(processed));
                }
                continue;
            }
            keys.push_back(key);
            if (keys.size() == limit) {
                break;
            }
        }
    }
    if (stats) {
        *stats = {count, processed};
    }
    return keys;
}

} // namespace lil::bench
