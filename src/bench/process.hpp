#pragma once

#include "measurement.hpp"

#include <functional>
#include <optional>

namespace lil::bench {

std::optional<Result> runInChild(const std::function<Result()>& run);

} // namespace lil::bench
