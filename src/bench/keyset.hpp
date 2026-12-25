#pragma once

#include <lil/lil.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace lil::bench {

using Keyset = std::vector<Key>;

enum class KeyWidth : std::uint8_t { UINT32 = 4, UINT64 = 8 };

enum class KeySource : std::uint8_t { UNIFORM, NORMAL, LOGNORMAL, PIECEWISE_LINEAR, SOSD };

struct KeysetInfo {
    std::string_view name;
    std::string_view legacyFile;
    KeyWidth width;
    KeySource source;
    std::size_t records = 0;
    std::size_t uniqueKeys = 0;

    bool operator==(const KeysetInfo& other) const {
        return name == other.name;
    }
};

struct KeysetOptions {
    static constexpr std::size_t FULL_SIZE = 200'000'000;

    std::filesystem::path dataDir;
    std::size_t size = 20'000'000;
    std::uint64_t seed = 1866;
    std::size_t segments = 0;
    bool full = false;

    std::size_t segmentsFor(const KeysetInfo& keyset) const;
};

KeysetInfo findKeyset(std::string_view name);
void checkGeneratedKeyset(const KeysetInfo& keyset, const KeysetOptions& options, const Keyset& keys);

Keyset makeKeyset(const KeysetInfo& keyset, const KeysetOptions& options, std::ostream* log = nullptr);

Keyset generateUniform(std::size_t count, KeyWidth width, std::uint64_t seed = 42);

Keyset generateNormal(std::size_t count, KeyWidth width, std::uint64_t seed = 42);

Keyset generateLognormal(std::size_t count, KeyWidth width, std::uint64_t seed = 42);

Keyset
generatePiecewiseLinear(std::size_t segments, KeyWidth width, std::size_t count = 10'000'000, std::uint64_t seed = 42);

struct SosdStats {
    std::uint64_t totalRecords = 0;
    std::uint64_t processedRecords = 0;
};

enum class SosdMode : std::uint8_t { PREFIX, FULL, FULL_DEDUP };

Keyset loadSosd(const std::filesystem::path& path,
                KeyWidth width,
                std::size_t limit,
                SosdStats* stats = nullptr,
                SosdMode mode = SosdMode::PREFIX);

namespace detail {
inline constexpr std::size_t SOSD_BLOCK_BYTES = 65'536;
} // namespace detail

} // namespace lil::bench
