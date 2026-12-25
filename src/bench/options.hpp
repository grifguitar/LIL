#pragma once

#include "workload.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace lil::bench {

struct DistributionInfo {
    Distribution type;
    std::string_view name;
    std::string_view shortName = name;

    bool operator==(const DistributionInfo& other) const {
        return type == other.type;
    }
};

inline constexpr DistributionInfo DISTRIBUTION_NAMES[]{{Distribution::UNIFORM, "uniform"},
                                                       {Distribution::ZIPF, "zipf"},
                                                       {Distribution::XY_90, "xy_90", "xy90"},
                                                       {Distribution::XY_99, "xy_99", "xy99"},
                                                       {Distribution::XY_9999, "xy_9999", "xy9999"}};

struct Options {
    std::vector<KeysetInfo> keysets;
    KeysetOptions input;
    std::vector<std::string_view> indexes;
    std::vector<DistributionInfo> workloads;
    std::size_t queries = 0;
    std::size_t repeats = 3;
    Mix mix = Mix::READ_ONLY;
    Layout layout = Layout::SHUFFLED;
    ReadMode readMode = ReadMode::FIND;

    std::string_view mixName() const {
        return mix == Mix::READ_ONLY ? "readonly" : "80-10-10";
    }
};

} // namespace lil::bench
