#include "factories.hpp"

#include <iterator>
#include <stdexcept>
#include <string>

namespace lil {
namespace {

struct Factory {
    std::string_view id;
    std::unique_ptr<Index> (*create)();
};

constexpr Factory FACTORIES[] = {
        {"map", detail::makeMapIndex},
        {"student", detail::makeStudentIndex},
        {"btree", detail::makeBTreeIndex},
#ifdef LIL_HAS_ALEX
        {"alex", detail::makeAlexIndex},
#endif
};

} // namespace

std::unique_ptr<Index> makeIndex(std::string_view id) {
    for (const auto& factory : FACTORIES) {
        if (factory.id == id) {
            return factory.create();
        }
    }
    throw std::invalid_argument("Unknown index: " + std::string(id));
}

std::vector<std::string_view> availableIndexes() {
    std::vector<std::string_view> names;
    names.reserve(std::size(FACTORIES));
    for (const auto& factory : FACTORIES) {
        names.push_back(factory.id);
    }
    return names;
}

} // namespace lil
