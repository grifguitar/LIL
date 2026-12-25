#pragma once

#include "workload.hpp"

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace lil::bench {

struct Result {
    std::chrono::duration<double> buildTime{};
    std::chrono::duration<double> queryTime{};
    std::size_t queryCount = 0;
    std::size_t finalSize = 0;
    bool valid = false;
    bool hasMeasurement() const;
};

using IndexFactory = std::function<std::unique_ptr<Index>()>;

Result
runOnce(const IndexFactory& createIndex, const Keyset& keys, const InitialMask& initial, const Workload& workload);

struct Medians {
    std::chrono::duration<double> buildTime;
    double operationsPerSecond;
};

std::optional<Medians> calculateMedians(const std::vector<Result>& results);

} // namespace lil::bench
