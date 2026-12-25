#include "factories.hpp"

#include <alex.h>

#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>

namespace lil::detail {
namespace {

class AlexIndex final : public Index {
    static constexpr Key MAX_KEY = std::numeric_limits<Key>::max();

    alex::Alex<Key, Value, alex::AlexCompare, std::allocator<Entry>, false> data;
    std::optional<Value> maxKeyValue;

public:
    void build(std::vector<Entry> entries) override {
        if (!entries.empty() && entries.back().first == MAX_KEY) {
            maxKeyValue = entries.back().second;
            entries.pop_back();
        }
        if (entries.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            throw std::length_error("Too many entries for ALEX bulk_load");
        }
        if (entries.size() == 1) {
            data.insert(entries.front());
        } else if (!entries.empty()) {
            data.bulk_load(entries.data(), static_cast<int>(entries.size()));
        }
    }

    bool find(Key key, Value& result) override {
        if (key == MAX_KEY) {
            if (!maxKeyValue) {
                return false;
            }
            result = *maxKeyValue;
            return true;
        }
        const auto* value = data.get_payload(key);
        if (value == nullptr) {
            return false;
        }
        result = *value;
        return true;
    }

    bool lower_bound(Key key, Entry& result) override {
        if (key != MAX_KEY) {
            auto it = data.lower_bound(key);
            if (!it.is_end()) {
                result = *it;
                return true;
            }
        }
        if (!maxKeyValue) {
            return false;
        }
        result = {MAX_KEY, *maxKeyValue};
        return true;
    }

    bool insert(Key key, Value value) override {
        if (key != MAX_KEY) {
            return data.insert(key, value).second;
        }
        if (maxKeyValue) {
            return false;
        }
        maxKeyValue = value;
        return true;
    }

    bool remove(Key key) override {
        if (key != MAX_KEY) {
            return data.erase(key) > 0;
        }
        const bool present = maxKeyValue.has_value();
        maxKeyValue.reset();
        return present;
    }

    std::size_t size() const override {
        return data.size() + maxKeyValue.has_value();
    }

    std::string id() const override {
        return "alex";
    }
};

} // namespace

std::unique_ptr<Index> makeAlexIndex() {
    return std::make_unique<AlexIndex>();
}

} // namespace lil::detail
