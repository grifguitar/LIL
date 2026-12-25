#include "measurement.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace lil::bench {

bool Result::hasMeasurement() const {
    return valid && queryCount > 0 && queryTime.count() > 0 && std::isfinite(queryTime.count()) &&
           buildTime.count() >= 0 && std::isfinite(buildTime.count());
}

namespace {

using Clock = std::chrono::steady_clock;

Clock::duration measureBuild(Index& index, std::vector<Entry>&& entries) {
    const auto start = Clock::now();
    index.build(std::move(entries));
    return Clock::now() - start;
}

template <class T> T median(std::vector<T>& values) {
    std::sort(values.begin(), values.end());
    const auto middle = values.size() / 2;
    if (values.size() % 2 != 0) {
        return values[middle];
    }
    return (values[middle - 1] + values[middle]) / 2;
}

template <ReadMode Mode> using ReadResult = std::conditional_t<Mode == ReadMode::FIND, Value, Entry>;

template <ReadMode Mode> void readKey(Index& index, Key key, ReadResult<Mode>& result) {
    bool found;
    if constexpr (Mode == ReadMode::FIND) {
        found = index.find(key, result);
    } else {
        found = index.lower_bound(key, result);
    }
    asm volatile("" : : "r"(found), "m"(result));
}

inline void consume(bool changed) {
    asm volatile("" : : "r"(changed));
}

template <ReadMode Mode> Result measureReadOnly(Index& index, std::vector<Entry>&& entries, const Workload& workload) {
    const auto buildTime = measureBuild(index, std::move(entries));
    ReadResult<Mode> result{};
    const auto queryStart = Clock::now();
    for (const Key key : workload.reads) {
        readKey<Mode>(index, key, result);
    }
    const auto queryTime = Clock::now() - queryStart;

    const auto finalSize = index.size();
    return {buildTime, queryTime, workload.reads.size(), finalSize, finalSize == workload.expectedFinalSize};
}

template <ReadMode Mode> Result measureMixed(Index& index, std::vector<Entry>&& entries, const Workload& workload) {
    const auto buildTime = measureBuild(index, std::move(entries));
    auto nextRead = workload.reads.begin();
    auto nextInsert = workload.inserts.begin();
    auto nextRemove = workload.removes.begin();
    ReadResult<Mode> result{};
    const auto queryStart = Clock::now();
    for (const auto operation : workload.operations) {
        switch (operation) {
            case Operation::READ:
                readKey<Mode>(index, *nextRead++, result);
                break;
            case Operation::INSERT: {
                const auto& [key, newValue] = *nextInsert++;
                consume(index.insert(key, newValue));
                break;
            }
            case Operation::REMOVE:
                consume(index.remove(*nextRemove++));
                break;
        }
    }
    const auto queryTime = Clock::now() - queryStart;

    const auto finalSize = index.size();
    return {buildTime, queryTime, workload.operations.size(), finalSize, finalSize == workload.expectedFinalSize};
}

Result runReadOnly(Index& index, std::vector<Entry> entries, const Workload& workload) {
    switch (workload.readMode) {
        case ReadMode::FIND:
            return measureReadOnly<ReadMode::FIND>(index, std::move(entries), workload);
        case ReadMode::LOWER_BOUND:
            return measureReadOnly<ReadMode::LOWER_BOUND>(index, std::move(entries), workload);
    }
    throw std::invalid_argument("Unknown read mode");
}

Result runMixed(Index& index, std::vector<Entry> entries, const Workload& workload) {
    switch (workload.readMode) {
        case ReadMode::FIND:
            return measureMixed<ReadMode::FIND>(index, std::move(entries), workload);
        case ReadMode::LOWER_BOUND:
            return measureMixed<ReadMode::LOWER_BOUND>(index, std::move(entries), workload);
    }
    throw std::invalid_argument("Unknown read mode");
}

} // namespace

Result
runOnce(const IndexFactory& createIndex, const Keyset& keys, const InitialMask& initial, const Workload& workload) {
    auto index = createIndex();
    if (!index) {
        throw std::invalid_argument("Index factory returned null");
    }
    const auto run = workload.operations.empty() ? runReadOnly : runMixed;
    return run(*index, makeEntries(keys, initial), workload);
}

std::optional<Medians> calculateMedians(const std::vector<Result>& results) {
    if (results.empty()) {
        return std::nullopt;
    }
    std::vector<std::chrono::duration<double>> buildTimes;
    std::vector<double> rates;
    buildTimes.reserve(results.size());
    rates.reserve(results.size());
    for (const auto& result : results) {
        if (!result.hasMeasurement()) {
            return std::nullopt;
        }
        buildTimes.push_back(result.buildTime);
        rates.push_back(static_cast<double>(result.queryCount) / result.queryTime.count());
    }
    return Medians{median(buildTimes), median(rates)};
}

} // namespace lil::bench
