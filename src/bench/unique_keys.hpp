#pragma once

#include "keyset.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

namespace lil::bench::detail {

std::optional<Key> scaleKey(double unit, KeyWidth width, Key randomBits);

template <typename NextKey> Keyset generateUnique(std::size_t count, NextKey nextKey) {
    constexpr int MAX_ROUNDS = 64;
    Keyset keys(count);
    auto tail = keys.begin();
    for (int round = 0; round < MAX_ROUNDS; ++round) {
        for (auto it = tail; it != keys.end(); ++it) {
            *it = nextKey();
        }
        std::sort(tail, keys.end());
        std::inplace_merge(keys.begin(), tail, keys.end());
        tail = std::unique(keys.begin(), keys.end());
        if (tail == keys.end()) {
            return keys;
        }
    }
    throw std::runtime_error("Could not generate enough distinct keys");
}

} // namespace lil::bench::detail
