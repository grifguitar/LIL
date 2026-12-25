#include "keyset.hpp"
#include "sampling.hpp"
#include "unique_keys.hpp"

#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace lil::bench {
namespace {

Key checkedMaxKey(std::size_t count, KeyWidth width) {
    if (width != KeyWidth::UINT32 && width != KeyWidth::UINT64) {
        throw std::invalid_argument("Expected a 32-bit or 64-bit key width");
    }
    const Key maxKey =
            width == KeyWidth::UINT32 ? std::numeric_limits<std::uint32_t>::max() : std::numeric_limits<Key>::max();
    if (count == 0 || count - 1 > maxKey) {
        throw std::invalid_argument("Invalid number of distinct keys for the selected width");
    }
    return maxKey;
}

template <typename Transform>
Keyset generateFromNormal(std::size_t count, KeyWidth width, std::uint64_t seed, Transform transform) {
    checkedMaxKey(count, width);
    auto random = makeRandom(seed, RandomStream::KEYS);
    std::normal_distribution<double> normal;
    return detail::generateUnique(count, [&] {
        constexpr int MAX_ATTEMPTS = 64;
        for (int attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
            const double unit = transform(normal(random));
            const Key randomBits = width == KeyWidth::UINT64 ? random() : 0;
            if (const auto key = detail::scaleKey(unit, width, randomBits)) {
                return *key;
            }
        }
        throw std::runtime_error("Could not sample a key in range");
    });
}

} // namespace

std::optional<Key> detail::scaleKey(double unit, KeyWidth width, Key randomBits) {
    if (!(unit >= 0.0 && unit < 1.0)) {
        return std::nullopt;
    }
    if (width == KeyWidth::UINT32) {
        return static_cast<Key>(std::ldexp(unit, 32));
    }
    constexpr int HIGH_BITS = std::numeric_limits<double>::digits;
    constexpr int LOW_BITS = std::numeric_limits<Key>::digits - HIGH_BITS;
    constexpr Key LOW_MASK = (Key{1} << LOW_BITS) - 1;
    const auto high = static_cast<Key>(std::ldexp(unit, HIGH_BITS));
    return (high << LOW_BITS) | (randomBits & LOW_MASK);
}

Keyset generateUniform(std::size_t count, KeyWidth width, std::uint64_t seed) {
    const Key maxKey = checkedMaxKey(count, width);
    auto random = makeRandom(seed, RandomStream::KEYS);
    return detail::generateUnique(count, [&] {
        return random() & maxKey;
    });
}

Keyset generateNormal(std::size_t count, KeyWidth width, std::uint64_t seed) {
    return generateFromNormal(count, width, seed, [](double z) {
        return 0.5 + z / 12.0;
    });
}

Keyset generateLognormal(std::size_t count, KeyWidth width, std::uint64_t seed) {
    return generateFromNormal(count, width, seed, [](double z) {
        return std::exp(z - 3.0);
    });
}

Keyset generatePiecewiseLinear(std::size_t segments, KeyWidth width, std::size_t count, std::uint64_t seed) {
    const Key maxKey = checkedMaxKey(count, width);
    if (count == 1 && segments == 1) {
        return {0};
    }
    const auto increments = count - 1;
    if (segments == 0 || segments > increments) {
        throw std::invalid_argument("Invalid number of linear segments");
    }
    const Key maxStep = maxKey / increments;
    if (segments > 1 && maxStep == 1) {
        throw std::invalid_argument("Not enough distinct steps for adjacent segments");
    }

    auto random = makeRandom(seed, RandomStream::KEYS);
    std::lognormal_distribution<double> weight(0.0, 2.0);
    std::vector<double> cumulativeWeights(segments);
    double totalWeight = 0.0;
    for (auto& cumulative : cumulativeWeights) {
        totalWeight += weight(random);
        cumulative = totalWeight;
    }

    Keyset keys;
    keys.reserve(count);
    keys.push_back(0);
    Key previousStep = 0;
    const double extra = static_cast<double>(increments - segments);
    for (std::size_t i = 0; i < segments; ++i) {
        const double fraction = cumulativeWeights[i] / totalWeight;
        const auto end = i + 1 == segments ? increments : i + 1 + static_cast<std::size_t>(extra * fraction);

        const Key choices = i == 0 ? maxStep : maxStep - 1;
        Key step = std::uniform_int_distribution<Key>(1, choices)(random);
        if (i != 0 && step >= previousStep) {
            ++step;
        }
        while (keys.size() <= end) {
            keys.push_back(keys.back() + step);
        }
        previousStep = step;
    }
    return keys;
}

} // namespace lil::bench
