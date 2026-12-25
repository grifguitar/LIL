#include <lil/lil.hpp>

#include <map>

namespace lil::detail {
namespace {

class StudentIndex final : public Index {
    std::map<Key, Value> data;

public:
    void build(std::vector<Entry> entries) override {
        data = std::map<Key, Value>(entries.begin(), entries.end());
    }

    bool find(Key key, Value& result) override {
        const auto it = data.find(key);
        if (it == data.end()) {
            return false;
        }
        result = it->second;
        return true;
    }

    bool lower_bound(Key key, Entry& result) override {
        const auto it = data.lower_bound(key);
        if (it == data.end()) {
            return false;
        }
        result = *it;
        return true;
    }

    bool insert(Key key, Value value) override {
        return data.emplace(key, value).second;
    }

    bool remove(Key key) override {
        return data.erase(key) != 0;
    }

    std::size_t size() const override {
        return data.size();
    }

    std::string id() const override {
        return "student";
    }
};

} // namespace

std::unique_ptr<Index> makeStudentIndex() {
    return std::make_unique<StudentIndex>();
}

} // namespace lil::detail
