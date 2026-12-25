#include "factories.hpp"

#if defined(__clang__) && defined(_LIBCPP_VERSION)
#pragma clang diagnostic push
#pragma clang diagnostic warning "-Wdeprecated-declarations"
#endif
#include <stx/btree.h>
#if defined(__clang__) && defined(_LIBCPP_VERSION)
#pragma clang diagnostic pop
#endif

namespace lil::detail {
namespace {

class BTreeIndex final : public Index {
    stx::btree<Key, Value> data;

public:
    void build(std::vector<Entry> entries) override {
        data.bulk_load(entries.begin(), entries.end());
    }

    bool find(Key key, Value& result) override {
        const auto it = data.find(key);
        if (it == data.end()) {
            return false;
        }
        result = it.data();
        return true;
    }

    bool lower_bound(Key key, Entry& result) override {
        const auto it = data.lower_bound(key);
        if (it == data.end()) {
            return false;
        }
        result = {it.key(), it.data()};
        return true;
    }

    bool insert(Key key, Value value) override {
        return data.insert(key, value).second;
    }

    bool remove(Key key) override {
        return data.erase_one(key);
    }

    std::size_t size() const override {
        return data.size();
    }

    std::string id() const override {
        return "btree";
    }
};

} // namespace

std::unique_ptr<Index> makeBTreeIndex() {
    return std::make_unique<BTreeIndex>();
}

} // namespace lil::detail
