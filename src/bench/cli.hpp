#pragma once

#include "options.hpp"

#include <iosfwd>
#include <string_view>
#include <vector>

namespace lil::bench {

void printHelp(std::ostream& out);
Options parseOptions(const std::vector<std::string_view>& args);

} // namespace lil::bench
