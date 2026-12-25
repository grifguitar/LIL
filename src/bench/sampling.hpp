#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace lil::bench {

enum class RandomStream : std::uint8_t {
    KEYS = 0,
    INITIAL = 1,
    PERMUTATION = 2,
    RANKS = 3,
    OPERATIONS = 4,
};

inline std::mt19937_64 makeRandom(std::uint64_t seed, RandomStream stream) {
    return std::mt19937_64(seed + static_cast<std::uint64_t>(stream));
}

inline std::size_t uniformPosition(std::size_t count, std::mt19937_64& random) {
    if (count == 0) {
        throw std::invalid_argument("Expected a positive number of positions");
    }
    return std::uniform_int_distribution<std::size_t>(0, count - 1)(random);
}

class ZipfDistribution {
    std::size_t maxRank;
    std::size_t groupCount = 0;

public:
    explicit ZipfDistribution(std::size_t count) : maxRank(count) {
        if (count == 0) {
            throw std::invalid_argument("Expected a positive number of ranks");
        }
        for (auto remaining = count; remaining != 0; remaining >>= 1) {
            ++groupCount;
        }
    }

    std::size_t operator()(std::mt19937_64& random) const {
        for (;;) {
            const auto group = uniformPosition(groupCount, random);
            const auto base = std::size_t{1} << group;
            const auto rank = base + uniformPosition(base, random);
            if (rank <= maxRank && uniformPosition(rank, random) < base) {
                return rank;
            }
        }
    }
};

class XYDistribution {
    std::size_t maxRank;
    std::size_t divisor;
    std::size_t hotCount;

public:
    XYDistribution(std::size_t count, std::size_t divisor) : maxRank(count), divisor(divisor) {
        if (count == 0) {
            throw std::invalid_argument("Expected a positive number of ranks");
        }
        if (divisor != 10 && divisor != 100 && divisor != 10'000) {
            throw std::invalid_argument("Expected an X/Y divisor of 10, 100 or 10000");
        }
        hotCount = std::max<std::size_t>(1, count / divisor);
    }

    std::size_t operator()(std::mt19937_64& random) const {
        if (maxRank == 1) {
            return 1;
        }
        if (uniformPosition(divisor, random) == 0) {
            return std::uniform_int_distribution<std::size_t>(hotCount + 1, maxRank)(random);
        }
        return std::uniform_int_distribution<std::size_t>(1, hotCount)(random);
    }
};

enum class Layout : std::uint8_t { SHUFFLED, LEFT, RIGHT };

class RankPermutation {
    std::size_t count;
    Layout layout;
    std::vector<std::uint32_t> positions;

public:
    RankPermutation(std::size_t count, std::uint64_t seed, Layout layout = Layout::SHUFFLED)
        : count(count), layout(layout) {
        if (count == 0) {
            throw std::invalid_argument("Expected a positive number of ranks");
        }
        if (layout == Layout::LEFT || layout == Layout::RIGHT) {
            return;
        }
        if (layout != Layout::SHUFFLED) {
            throw std::invalid_argument("Unknown rank layout");
        }
        if (count - 1 > std::numeric_limits<std::uint32_t>::max()) {
            throw std::invalid_argument("Invalid number of ranks for a 32-bit permutation");
        }

        positions.resize(count);
        std::iota(positions.begin(), positions.end(), std::size_t{0});
        auto random = makeRandom(seed, RandomStream::PERMUTATION);
        std::shuffle(positions.begin(), positions.end(), random);
    }

    std::size_t position(std::size_t rank) const {
        if (layout == Layout::SHUFFLED) {
            return positions.at(rank - 1);
        }
        if (rank == 0 || rank > count) {
            throw std::out_of_range("Rank outside [1, count]");
        }
        return layout == Layout::LEFT ? rank - 1 : count - rank;
    }
};

} // namespace lil::bench
