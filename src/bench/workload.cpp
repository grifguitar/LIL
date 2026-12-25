#include "workload.hpp"

#include "sampling.hpp"

#include <algorithm>
#include <stdexcept>

namespace lil::bench {
namespace {

constexpr std::uint64_t CHECKSUM_MULTIPLIER = 1'000'003;

void checkMaskSize(const Keyset& keys, const InitialMask& initial) {
    if (initial.size() != keys.size()) {
        throw std::invalid_argument("Initial mask size must match keyset size");
    }
}

void prepareMixed(Workload& workload, std::size_t queryCount, std::uint64_t seed) {
    if (queryCount % 10 != 0) {
        throw std::invalid_argument("Expected a multiple of 10 queries for the 80-10-10 mix");
    }

    const auto tenth = queryCount / 10;
    auto& operations = workload.operations;
    operations.reserve(queryCount);
    operations.insert(operations.end(), 8 * tenth, Operation::READ);
    operations.insert(operations.end(), tenth, Operation::INSERT);
    operations.insert(operations.end(), tenth, Operation::REMOVE);
    auto random = makeRandom(seed, RandomStream::OPERATIONS);
    std::shuffle(operations.begin(), operations.end(), random);

    workload.reads.reserve(8 * tenth);
    workload.inserts.reserve(tenth);
    workload.removes.reserve(tenth);
}

} // namespace

InitialMask makeInitialMask(std::size_t count, std::uint64_t seed) {
    if (count == 0) {
        throw std::invalid_argument("Expected a non-empty keyset");
    }
    auto needed = std::max<std::size_t>(1, count / 2);
    InitialMask mask(count);
    auto random = makeRandom(seed, RandomStream::INITIAL);
    for (std::size_t i = 0; i < count; ++i) {
        if (uniformPosition(count - i, random) < needed) {
            mask[i] = true;
            --needed;
        }
    }
    return mask;
}

Value valueFor(Key key, std::uint64_t version) noexcept {
    std::uint64_t mixed = key + 0x9e3779b97f4a7c15ULL;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return (mixed ^ (mixed >> 31)) ^ version;
}

std::vector<Entry> makeEntries(const Keyset& keys, const InitialMask& initial) {
    checkMaskSize(keys, initial);
    std::vector<Entry> entries;
    entries.reserve(std::count(initial.begin(), initial.end(), true));
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (initial[i]) {
            entries.emplace_back(keys[i], valueFor(keys[i], 0));
        }
    }
    return entries;
}

Workload generateWorkload(const Keyset& keys,
                          const InitialMask& initial,
                          Distribution distribution,
                          Mix mix,
                          std::size_t queryCount,
                          std::uint64_t seed,
                          Layout layout,
                          ReadMode readMode) {
    checkMaskSize(keys, initial);
    if (readMode != ReadMode::FIND && readMode != ReadMode::LOWER_BOUND) {
        throw std::invalid_argument("Unknown read mode");
    }
    const auto initialSize = static_cast<std::size_t>(std::count(initial.begin(), initial.end(), true));
    if (keys.empty() || (initialSize == 0 && readMode == ReadMode::FIND)) {
        throw std::invalid_argument("Expected a non-empty initial set");
    }
    if (queryCount == 0) {
        throw std::invalid_argument("Expected a positive number of queries");
    }

    Workload workload;
    InitialMask present;
    workload.readMode = readMode;
    workload.expectedFinalSize = initialSize;
    if (mix == Mix::READ_ONLY) {
        workload.reads.reserve(queryCount);
    } else if (mix == Mix::MIXED_80_10_10) {
        prepareMixed(workload, queryCount, seed);
        present = initial;
    } else {
        throw std::invalid_argument("Unsupported operation mix");
    }

    const auto append = [&](std::size_t index, std::size_t position) {
        const Key key = keys[position];
        const auto op = mix == Mix::READ_ONLY ? Operation::READ : workload.operations[index];
        switch (op) {
            case Operation::READ:
                workload.reads.push_back(key);
                break;
            case Operation::INSERT:
                workload.inserts.emplace_back(key, valueFor(key, workload.inserts.size() + 1));
                workload.expectedFinalSize += !present[position];
                present[position] = true;
                break;
            case Operation::REMOVE:
                workload.removes.push_back(key);
                workload.expectedFinalSize -= present[position];
                present[position] = false;
                break;
        }
    };

    const auto keyCount = keys.size();
    auto random = makeRandom(seed, RandomStream::RANKS);
    const auto fillRanked = [&](const auto& drawRank) {
        const RankPermutation permutation(keyCount, seed, layout);
        for (std::size_t i = 0; i < queryCount; ++i) {
            append(i, permutation.position(drawRank(random)));
        }
    };

    switch (distribution) {
        case Distribution::UNIFORM:
            for (std::size_t i = 0; i < queryCount; ++i) {
                append(i, uniformPosition(keyCount, random));
            }
            break;
        case Distribution::ZIPF:
            fillRanked(ZipfDistribution(keyCount));
            break;
        case Distribution::XY_90:
            fillRanked(XYDistribution(keyCount, 10));
            break;
        case Distribution::XY_99:
            fillRanked(XYDistribution(keyCount, 100));
            break;
        case Distribution::XY_9999:
            fillRanked(XYDistribution(keyCount, 10'000));
            break;
        default:
            throw std::invalid_argument("Unknown query distribution");
    }
    return workload;
}

std::uint64_t keyChecksum(const Keyset& keys) {
    std::uint64_t sum = 0;
    for (const auto key : keys) {
        sum = sum * CHECKSUM_MULTIPLIER + key;
    }
    return sum;
}

std::uint64_t initialChecksum(const Keyset& keys, const InitialMask& initial) {
    checkMaskSize(keys, initial);
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (initial[i]) {
            sum = sum * CHECKSUM_MULTIPLIER + keys[i];
        }
    }
    return sum;
}

std::uint64_t queryChecksum(const Workload& workload) {
    if (workload.operations.empty()) {
        return keyChecksum(workload.reads);
    }
    std::uint64_t sum = 0;
    const auto add = [&](std::uint64_t value) {
        sum = sum * CHECKSUM_MULTIPLIER + value;
    };
    add(workload.operations.size());
    for (const auto op : workload.operations) {
        add(static_cast<std::uint64_t>(op));
    }
    for (const auto key : workload.reads) {
        add(key);
    }
    for (const auto& [key, value] : workload.inserts) {
        add(key);
        add(value);
    }
    for (const auto key : workload.removes) {
        add(key);
    }
    return sum;
}

} // namespace lil::bench
