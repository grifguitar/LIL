#include "benchmark.hpp"
#include "cli.hpp"
#include "measurement.hpp"
#include "process.hpp"
#include "report.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace {
using namespace lil;
using namespace lil::bench;

TEST(Keysets, OrderUniquenessAndReproducibility) {
    KeysetOptions options;
    options.size = 2000;
    for (const auto name : {"uniform32", "linear32", "uniform64", "normal64", "lognormal64", "linear64"}) {
        SCOPED_TRACE(name);
        const auto info = findKeyset(name);
        const auto keys = makeKeyset(info, options);
        ASSERT_EQ(keys.size(), options.size);
        EXPECT_EQ(keys, makeKeyset(info, options));
        EXPECT_EQ(std::adjacent_find(keys.begin(), keys.end(), std::greater_equal<Key>()), keys.end());
    }
}

TEST(Workloads, SameInputsAndFinalSizeForBothReadModes) {
    const auto keys = generateUniform(2000, KeyWidth::UINT32);
    const auto mask = makeInitialMask(keys.size());
    const auto create = [] {
        return makeIndex("map");
    };
    constexpr std::size_t QUERIES = 1000;
    for (const auto& distribution : DISTRIBUTION_NAMES) {
        SCOPED_TRACE(distribution.name);
        for (const auto layout : {Layout::SHUFFLED, Layout::LEFT, Layout::RIGHT}) {
            if (layout != Layout::SHUFFLED && distribution.type == Distribution::UNIFORM) {
                continue;
            }
            for (const auto mix : {Mix::READ_ONLY, Mix::MIXED_80_10_10}) {
                const auto generate = [&](ReadMode mode) {
                    return generateWorkload(keys, mask, distribution.type, mix, QUERIES, 733, layout, mode);
                };
                const auto find = generate(ReadMode::FIND);
                const auto bound = generate(ReadMode::LOWER_BOUND);
                EXPECT_EQ(find.operations, bound.operations);
                EXPECT_EQ(find.reads, bound.reads);
                EXPECT_EQ(find.inserts, bound.inserts);
                EXPECT_EQ(find.removes, bound.removes);
                const auto writes = mix == Mix::READ_ONLY ? 0 : QUERIES / 10;
                EXPECT_EQ(find.inserts.size(), writes);
                EXPECT_EQ(find.removes.size(), writes);
                EXPECT_EQ(find.reads.size(), QUERIES - 2 * writes);
                EXPECT_TRUE(runOnce(create, keys, mask, find).valid);
                EXPECT_TRUE(runOnce(create, keys, mask, bound).valid);
            }
        }
    }
}

TEST(Benchmark, RejectUnexpectedFinalSize) {
    const auto keys = generateUniform(200, KeyWidth::UINT64);
    const auto mask = makeInitialMask(keys.size());
    auto workload = generateWorkload(keys, mask, Distribution::UNIFORM, Mix::MIXED_80_10_10, 1000);
    ++workload.expectedFinalSize;
    const auto result = runOnce(
            [] {
                return makeIndex("map");
            },
            keys,
            mask,
            workload);
    EXPECT_FALSE(result.hasMeasurement());
}

TEST(Benchmark, FailedMeasurementsHaveNoMedian) {
    Result valid;
    valid.valid = true;
    valid.queryTime = std::chrono::seconds(1);
    valid.queryCount = 100;
    ASSERT_TRUE(calculateMedians({valid}));
    EXPECT_FALSE(calculateMedians({valid, Result{}, valid}));
    EXPECT_FALSE(runInChild([]() -> Result {
        throw std::runtime_error("index failure");
    }));
}

TEST(Options, RejectInvalidExperiments) {
    EXPECT_THROW(parseOptions({"-i", "student,student"}), std::invalid_argument);
    EXPECT_THROW(parseOptions({"-i", "student", "--full", "--size", "10"}), std::invalid_argument);
    EXPECT_THROW(parseOptions({"-i", "student", "--mixed", "--queries", "13"}), std::invalid_argument);
    EXPECT_EQ(parseOptions({}).layout, Layout::SHUFFLED);
    EXPECT_EQ(parseOptions({"--layout", "shuffled"}).layout, Layout::SHUFFLED);
    EXPECT_EQ(parseOptions({"--layout", "left"}).layout, Layout::LEFT);
    EXPECT_EQ(parseOptions({"--layout", "right"}).layout, Layout::RIGHT);
    EXPECT_THROW(parseOptions({"--layout", "unknown"}), std::invalid_argument);
    EXPECT_THROW(parseOptions({"--layout", "left", "--layout", "right"}), std::invalid_argument);
    for (const auto flag : {"--csv", "--check-data", "--left", "--right", "--no-shuffle-wload", "--data-dir"}) {
        EXPECT_THROW(parseOptions({flag}), std::invalid_argument);
    }
}

TEST(Report, OneHeaderAndOneRowPerRepeat) {
    const auto options = parseOptions({"-i", "student", "--size", "20", "--queries", "10"});
    const auto& info = options.keysets.front();
    const Result sample{std::chrono::seconds(1), std::chrono::seconds(2), 10, 10, true};
    ProfileResult row{"student", "uniform", {sample, sample, sample}, 11, 12, 13, 10};
    std::ostringstream csv;
    std::ostringstream log;
    Report report(csv, log);
    report.write(options, info, 10, row);
    report.write(options, info, 10, row);
    EXPECT_EQ(report.status(), 0);
    std::istringstream lines(csv.str());
    std::string line;
    ASSERT_TRUE(std::getline(lines, line));
    EXPECT_EQ(line,
              "keyset,size,initial,queries,seed,segments,distribution,mix,layout,index,repeat,repeats,status,"
              "build_s,query_s,final_size,keys_checksum,queries_checksum,initial_checksum,read_mode,reads");
    for (int i = 0; i < 6; ++i) {
        ASSERT_TRUE(std::getline(lines, line));
        EXPECT_EQ(line,
                  "uniform32,20,10,10,1866,0,uniform,readonly,-,student," + std::to_string(i % 3 + 1) +
                          ",3,OK,1,2,10,11,12,13,find,10");
    }
    EXPECT_FALSE(std::getline(lines, line));
    EXPECT_NE(log.str().find("ops/s=5"), std::string::npos);
    row.repeats.pop_back();
    report.write(options, info, 10, row);
    EXPECT_EQ(report.status(), 1);
    EXPECT_NE(csv.str().find(",ERROR,"), std::string::npos);
}

} // namespace
