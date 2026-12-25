#pragma once

#include "measurement.hpp"
#include "options.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <string_view>
#include <vector>

namespace lil::bench {

struct ProfileResult {
    std::string_view index;
    std::string_view distribution;
    std::vector<Result> repeats;
    std::uint64_t keysChecksum = 0;
    std::uint64_t queriesChecksum = 0;
    std::uint64_t initialChecksum = 0;
    std::size_t readCount = 0;
};

void runProfiles(const Keyset& keys,
                 const InitialMask& initial,
                 const Options& options,
                 const std::function<void(ProfileResult)>& emit,
                 std::ostream* log = nullptr);

} // namespace lil::bench
