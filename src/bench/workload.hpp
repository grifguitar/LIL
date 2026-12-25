#pragma once

#include "keyset.hpp"
#include "sampling.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lil::bench {

enum class Distribution : std::uint8_t { UNIFORM, ZIPF, XY_90, XY_99, XY_9999 };

enum class Mix : std::uint8_t { READ_ONLY, MIXED_80_10_10 };
enum class ReadMode : std::uint8_t { FIND, LOWER_BOUND };
enum class Operation : std::uint8_t { READ, INSERT, REMOVE };

struct Workload {
    std::vector<Operation> operations;
    std::vector<Key> reads;
    std::vector<Entry> inserts;
    std::vector<Key> removes;
    std::size_t expectedFinalSize = 0;
    ReadMode readMode = ReadMode::FIND;
};

using InitialMask = std::vector<bool>;

InitialMask makeInitialMask(std::size_t count, std::uint64_t seed = 42);

Value valueFor(Key key, std::uint64_t version) noexcept;

std::vector<Entry> makeEntries(const Keyset& keys, const InitialMask& initial);

Workload generateWorkload(const Keyset& keys,
                          const InitialMask& initial,
                          Distribution distribution,
                          Mix mix,
                          std::size_t queryCount,
                          std::uint64_t seed = 42,
                          Layout layout = Layout::SHUFFLED,
                          ReadMode readMode = ReadMode::FIND);

std::uint64_t keyChecksum(const Keyset& keys);
std::uint64_t initialChecksum(const Keyset& keys, const InitialMask& initial);
std::uint64_t queryChecksum(const Workload& workload);

} // namespace lil::bench
