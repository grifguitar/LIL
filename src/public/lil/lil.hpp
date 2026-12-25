#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lil {

using Key = std::uint64_t;
using Value = std::uint64_t;
using Entry = std::pair<Key, Value>;

class Index {
public:
    virtual ~Index() = default;

    virtual void build(std::vector<Entry> data) = 0;

    virtual bool find(Key key, Value& result) = 0;

    virtual bool lower_bound(Key key, Entry& result) = 0;

    virtual bool insert(Key key, Value value) = 0;

    virtual bool remove(Key key) = 0;

    virtual std::size_t size() const = 0;

    virtual std::string id() const = 0;
};

std::unique_ptr<Index> makeIndex(std::string_view id);

std::vector<std::string_view> availableIndexes();

} // namespace lil
