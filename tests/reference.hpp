#pragma once

#include "workload.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <map>
#include <random>

namespace lil::tests {

using namespace bench;

constexpr Key MAX_KEY = std::numeric_limits<Key>::max();
constexpr Key HIGH_BIT = Key{1} << 63;

class IndexTest : public testing::TestWithParam<std::string_view> {
protected:
    std::unique_ptr<Index> index;
    std::map<Key, Value> reference;

    void initialize(const std::vector<Entry>& entries) {
        reference = {entries.begin(), entries.end()};
        index = makeIndex(GetParam());
        ASSERT_EQ(index->id(), GetParam());
        index->build(entries);
        ASSERT_EQ(index->size(), reference.size());
    }

    void build(const std::vector<Entry>& entries) {
        ASSERT_NO_FATAL_FAILURE(initialize(entries));
        for (const auto& entry : entries) {
            ASSERT_NO_FATAL_FAILURE(check(entry.first));
        }
    }

    void checkFind(Key key) {
        const auto found = reference.find(key);
        Value value = found != reference.end() ? ~found->second : 0;
        ASSERT_EQ(index->find(key, value), found != reference.end());
        if (found != reference.end()) {
            ASSERT_EQ(value, found->second);
        }
    }

    void checkBound(Key key) {
        const auto bound = reference.lower_bound(key);
        Entry result = bound != reference.end() ? Entry{~bound->first, ~bound->second} : Entry{};
        ASSERT_EQ(index->lower_bound(key, result), bound != reference.end());
        if (bound != reference.end()) {
            ASSERT_EQ(result, Entry(*bound));
        }
    }

    void check(Key key) {
        SCOPED_TRACE(key);
        ASSERT_NO_FATAL_FAILURE(checkFind(key));
        ASSERT_NO_FATAL_FAILURE(checkBound(key));
    }

    void mutate(Operation operation, Key key, Value value) {
        if (operation == Operation::INSERT) {
            ASSERT_EQ(index->insert(key, value), reference.emplace(key, value).second);
        } else {
            ASSERT_EQ(operation, Operation::REMOVE);
            ASSERT_EQ(index->remove(key), reference.erase(key) != 0);
        }
        ASSERT_EQ(index->size(), reference.size());
    }

    void update(Operation operation, Key key, Value value = 0) {
        SCOPED_TRACE(key);
        ASSERT_NO_FATAL_FAILURE(mutate(operation, key, value));
        ASSERT_NO_FATAL_FAILURE(check(key));
        if (key > 0) {
            ASSERT_NO_FATAL_FAILURE(check(key - 1));
        }
        if (key < MAX_KEY) {
            ASSERT_NO_FATAL_FAILURE(check(key + 1));
        }
    }
};

} // namespace lil::tests
