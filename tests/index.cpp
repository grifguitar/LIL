#include "reference.hpp"

#include "options.hpp"

#include <numeric>

namespace lil::tests {

TEST_P(IndexTest, EmptySingletonAndDuplicates) {
    for (const Key key : {Key{0}, HIGH_BIT, MAX_KEY}) {
        ASSERT_NO_FATAL_FAILURE(build({}));
        ASSERT_NO_FATAL_FAILURE(check(key));
        ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, key));
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, MAX_KEY));
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, 0));
        ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, key));
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, 0));
        ASSERT_NO_FATAL_FAILURE(build({{key, 42}}));
        ASSERT_NO_FATAL_FAILURE(check(0));
        ASSERT_NO_FATAL_FAILURE(check(MAX_KEY));
    }
}

TEST_P(IndexTest, UnsignedBoundariesAndGaps) {
    const Keyset probes{0, 1, 2, HIGH_BIT - 1, HIGH_BIT, HIGH_BIT + 1, MAX_KEY - 2, MAX_KEY - 1, MAX_KEY};
    ASSERT_NO_FATAL_FAILURE(build({{0, MAX_KEY}, {HIGH_BIT, 7}, {MAX_KEY, 0}}));
    for (const auto key : probes) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, key));
    }
    for (const auto key : probes) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, MAX_KEY - key));
    }
    for (auto it = probes.rbegin(); it != probes.rend(); ++it) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, *it));
        for (const auto key : probes) {
            ASSERT_NO_FATAL_FAILURE(check(key));
        }
    }
}

TEST_P(IndexTest, PrecisionAndExtrapolation) {
    ASSERT_NO_FATAL_FAILURE(build({{0, 10}, {1, 20}}));
    ASSERT_NO_FATAL_FAILURE(check(HIGH_BIT));
    ASSERT_NO_FATAL_FAILURE(check(MAX_KEY - 1));
    for (const Key start : {Key{1} << 53, MAX_KEY - 1024}) {
        std::vector<Entry> entries;
        for (Key offset = 0; offset < 1024; offset += 2) {
            entries.emplace_back(start + offset, offset);
        }
        ASSERT_NO_FATAL_FAILURE(build(entries));
        ASSERT_NO_FATAL_FAILURE(check(0));
        for (Key offset = 0; offset < 1024; offset += 2) {
            ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, start + offset));
            ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, start + offset + 1, MAX_KEY - offset));
        }
        for (Key offset = 0; offset < 1024; ++offset) {
            ASSERT_NO_FATAL_FAILURE(check(start + offset));
        }
    }
}

TEST_P(IndexTest, ClustersAndLowerBound) {
    std::vector<Entry> entries;
    for (Key base : {Key{1000}, Key{1} << 34, Key{1} << 47}) {
        for (Key offset = 0; offset < 1000; offset += 3) {
            entries.emplace_back(base + offset, MAX_KEY - offset);
        }
    }
    ASSERT_NO_FATAL_FAILURE(build(entries));
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(check(entry.first - 1));
        ASSERT_NO_FATAL_FAILURE(check(entry.first + 1));
    }
    ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, entries.front().first));
    ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, entries.back().first));
    ASSERT_NO_FATAL_FAILURE(check(0));
    ASSERT_NO_FATAL_FAILURE(check(MAX_KEY));
}

TEST_P(IndexTest, DenseRangesAcrossWordBoundaries) {
    for (const Key count : {63U, 64U, 65U, 127U, 128U, 129U}) {
        SCOPED_TRACE(count);
        std::vector<Entry> entries;
        for (Key key = 0; key < 2 * count; key += 2) {
            entries.emplace_back(key, key);
        }
        ASSERT_NO_FATAL_FAILURE(build(entries));
        for (Key key = 1; key < 2 * count; key += 2) {
            ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, key));
        }
        for (Key key = 63; key < 2 * count; key += 64) {
            ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, key));
            ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, key + 1));
            ASSERT_NO_FATAL_FAILURE(check(key));
            ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key + 1, MAX_KEY));
            ASSERT_NO_FATAL_FAILURE(check(key));
            ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, HIGH_BIT));
        }
        for (Key key = 0; key <= 2 * count; ++key) {
            ASSERT_NO_FATAL_FAILURE(check(key));
        }
    }
}

TEST_P(IndexTest, DescendingGrowth) {
    ASSERT_NO_FATAL_FAILURE(build({}));
    for (Key key = 2048; key != 0; --key) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, HIGH_BIT + key));
    }
    for (Key key = 1; key <= 2048; ++key) {
        ASSERT_NO_FATAL_FAILURE(check(key));
    }
}

TEST_P(IndexTest, GrowthDeletionAndRefill) {
    Keyset keys(2048);
    std::iota(keys.begin(), keys.end(), Key{1});
    auto random = makeRandom(701, RandomStream::KEYS);
    std::vector<Entry> entries;
    for (const auto key : keys) {
        entries.emplace_back(3 * key, random());
    }
    ASSERT_NO_FATAL_FAILURE(build(entries));
    for (int round = 0; round < 3; ++round) {
        if (round > 0) {
            for (const auto key : keys) {
                ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, 3 * key, random()));
            }
        }
        for (Key key = 0; key <= 3 * keys.size() + 1; ++key) {
            ASSERT_NO_FATAL_FAILURE(check(key));
        }
        std::shuffle(keys.begin(), keys.end(), random);
        for (const auto key : keys) {
            ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, 3 * key));
        }
        ASSERT_EQ(index->size(), 0U);
        ASSERT_NO_FATAL_FAILURE(check(0));
        ASSERT_NO_FATAL_FAILURE(check(MAX_KEY));
    }
}

TEST_P(IndexTest, IndependentInstancesAndOwnedInput) {
    {
        std::vector<Entry> entries{{0, MAX_KEY}, {10, 0}, {MAX_KEY, 42}};
        ASSERT_NO_FATAL_FAILURE(initialize(entries));
        entries.assign(64, Entry{1, 1});
    }
    auto other = std::move(index);
    auto otherReference = std::move(reference);
    ASSERT_NO_FATAL_FAILURE(build({{0, 0}, {20, MAX_KEY}}));

    const auto checkBoth = [&] {
        for (int pass = 0; pass < 2; ++pass) {
            ASSERT_EQ(index->size(), reference.size());
            for (const Key key : {Key{0}, Key{1}, Key{9}, Key{10}, Key{11}, Key{20}, MAX_KEY}) {
                ASSERT_NO_FATAL_FAILURE(check(key));
            }
            std::swap(index, other);
            std::swap(reference, otherReference);
        }
    };
    ASSERT_NO_FATAL_FAILURE(checkBoth());
    ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, 0));
    ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, 10, 123));
    ASSERT_NO_FATAL_FAILURE(checkBoth());
    ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, 10));
    ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, 20));
    ASSERT_NO_FATAL_FAILURE(checkBoth());
    index.reset();
    index = std::move(other);
    reference = std::move(otherReference);
    ASSERT_NO_FATAL_FAILURE(check(0));
    ASSERT_NO_FATAL_FAILURE(check(10));
    ASSERT_NO_FATAL_FAILURE(check(MAX_KEY));
    ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, 20, 7));
}

TEST_P(IndexTest, RandomInterleaving) {
    for (const auto seed : {17U, 31U, 73U}) {
        SCOPED_TRACE(seed);
        auto random = makeRandom(seed, RandomStream::KEYS);
        ASSERT_NO_FATAL_FAILURE(build({{1, random()}, {101, random()}, {1001, random()}}));
        std::uniform_int_distribution<Key> sample(0, 1500);
        for (int step = 0; step < 5000; ++step) {
            SCOPED_TRACE(step);
            const auto key = sample(random);
            if (random() % 2 == 0) {
                ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, key, random()));
            } else {
                ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, key));
            }
            ASSERT_NO_FATAL_FAILURE(check(sample(random)));
        }
        for (Key key = 0; key <= sample.max(); ++key) {
            ASSERT_NO_FATAL_FAILURE(check(key));
        }
    }
}

TEST_P(IndexTest, ReplayGeneratedWorkloads) {
    const auto replay = [&](const Keyset& keys,
                            Distribution distribution,
                            Mix mix,
                            Layout layout,
                            std::uint64_t seed,
                            std::size_t count) {
        const auto mask = makeInitialMask(keys.size(), seed);
        const auto workload = generateWorkload(keys, mask, distribution, mix, count, seed, layout);
        ASSERT_NO_FATAL_FAILURE(build(makeEntries(keys, mask)));
        std::size_t read = 0, insert = 0, remove = 0;
        for (std::size_t i = 0; i < count; ++i) {
            SCOPED_TRACE(i);
            const auto op = mix == Mix::READ_ONLY ? Operation::READ : workload.operations.at(i);
            if (op == Operation::READ) {
                ASSERT_NO_FATAL_FAILURE(check(workload.reads.at(read++)));
            } else if (op == Operation::INSERT) {
                const auto& entry = workload.inserts.at(insert++);
                ASSERT_NO_FATAL_FAILURE(update(op, entry.first, entry.second));
            } else {
                ASSERT_NO_FATAL_FAILURE(update(op, workload.removes.at(remove++)));
            }
        }
        ASSERT_EQ(read, workload.reads.size());
        ASSERT_EQ(insert, workload.inserts.size());
        ASSERT_EQ(remove, workload.removes.size());
        ASSERT_EQ(reference.size(), workload.expectedFinalSize);
        for (const auto key : keys) {
            ASSERT_NO_FATAL_FAILURE(check(key));
        }
    };

    const auto keys = generateUniform(1000, KeyWidth::UINT64);
    for (const auto& distribution : DISTRIBUTION_NAMES) {
        SCOPED_TRACE(distribution.name);
        for (const auto mix : {Mix::READ_ONLY, Mix::MIXED_80_10_10}) {
            ASSERT_NO_FATAL_FAILURE(replay(keys, distribution.type, mix, Layout::SHUFFLED, 42, 2000));
        }
    }

    Keyset high;
    high.reserve(2000);
    for (Key i = 2000; i > 0; --i) {
        high.push_back(MAX_KEY - 1 - (i - 1) * (i - 1));
    }
    ASSERT_NO_FATAL_FAILURE(replay(high, Distribution::UNIFORM, Mix::READ_ONLY, Layout::SHUFFLED, 1866, 10000));
    for (const auto layout : {Layout::LEFT, Layout::RIGHT}) {
        ASSERT_NO_FATAL_FAILURE(replay(high, Distribution::ZIPF, Mix::MIXED_80_10_10, layout, 1866, 2000));
    }
}

TEST_P(IndexTest, LowerBoundPastBitmapEnd) {
    std::vector<Entry> entries;
    entries.reserve(90);
    for (Key key = 0; key < 89; ++key) {
        entries.emplace_back(key, key);
    }
    entries.emplace_back(1'000'000'000, 89);
    ASSERT_NO_FATAL_FAILURE(build(entries));
    ASSERT_NO_FATAL_FAILURE(check(1'000'000'001));
    ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, 1'000'000'000));
    ASSERT_NO_FATAL_FAILURE(check(1'000'000'001));
}

TEST_P(IndexTest, DenseMaximumKeys) {
    std::vector<Entry> entries;
    entries.reserve(8192);
    for (Key i = 0; i < 8192; ++i) {
        entries.emplace_back(MAX_KEY - 8192 + i, i);
    }
    ASSERT_NO_FATAL_FAILURE(build(entries));
    ASSERT_NO_FATAL_FAILURE(check(MAX_KEY));
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::REMOVE, entry.first));
    }
    ASSERT_EQ(index->size(), 0U);
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, entry.first, entry.second));
    }
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(check(entry.first));
    }
}

TEST_P(IndexTest, DenseHighKeysThenLowInserts) {
    for (const Key count : {1024U, 2048U, 4000U}) {
        SCOPED_TRACE(count);
        std::vector<Entry> entries;
        entries.reserve(count);
        for (Key key = MAX_KEY - count; key < MAX_KEY; ++key) {
            entries.emplace_back(key, key);
        }
        ASSERT_NO_FATAL_FAILURE(build(entries));
        for (Key i = 0; i < 6; ++i) {
            ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, i, i));
        }
        ASSERT_NO_FATAL_FAILURE(check(6));
        for (const auto& entry : entries) {
            ASSERT_NO_FATAL_FAILURE(check(entry.first));
        }
    }
}

TEST_P(IndexTest, QuadraticHighKeys) {
    std::vector<Entry> entries;
    entries.reserve(1024);
    for (Key i = 1024; i > 0; --i) {
        entries.emplace_back(MAX_KEY - 1 - (i - 1) * (i - 1), i);
    }
    ASSERT_NO_FATAL_FAILURE(build(entries));
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(check(entry.first + 1));
    }
}

TEST_P(IndexTest, ExpansionToMaximumKeys) {
    std::vector<Entry> entries;
    entries.reserve(65536);
    for (Key i = 0; i < 65536; ++i) {
        entries.emplace_back(i * i, i);
    }
    ASSERT_NO_FATAL_FAILURE(build(entries));
    for (Key i = 0; i < 500; ++i) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, MAX_KEY - 1 - i, i));
    }
    for (Key i = 0; i < 500; ++i) {
        ASSERT_NO_FATAL_FAILURE(check(MAX_KEY - 1 - i));
    }
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(check(entry.first));
    }
}

TEST_P(IndexTest, ExpansionToMinimumKeys) {
    std::vector<Entry> entries;
    entries.reserve(4096);
    for (Key i = 4096; i > 0; --i) {
        entries.emplace_back(MAX_KEY - (i << 20), i);
    }
    ASSERT_NO_FATAL_FAILURE(build(entries));
    for (Key i = 0; i < 500; ++i) {
        ASSERT_NO_FATAL_FAILURE(update(Operation::INSERT, i, MAX_KEY - i));
    }
    for (Key i = 0; i < 500; ++i) {
        ASSERT_NO_FATAL_FAILURE(check(i));
    }
    for (const auto& entry : entries) {
        ASSERT_NO_FATAL_FAILURE(check(entry.first));
    }
}

INSTANTIATE_TEST_SUITE_P(Indexes, IndexTest, testing::ValuesIn(availableIndexes()), [](const auto& info) {
    return std::string(info.param);
});

} // namespace lil::tests
