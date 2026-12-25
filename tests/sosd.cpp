#include "keyset.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <stdexcept>

namespace {
using namespace lil;
using namespace lil::bench;

class Sosd : public testing::Test {
protected:
    KeysetOptions options;

    void SetUp() override {
        char directory[] = "sosd-XXXXXX";
        ASSERT_NE(::mkdtemp(directory), nullptr);
        options.dataDir = directory;
    }

    void TearDown() override {
        if (!options.dataDir.empty()) {
            std::filesystem::remove_all(options.dataDir);
        }
    }

    void write(std::string_view name, std::initializer_list<Key> words) {
        std::ofstream file(options.dataDir / name, std::ios::binary);
        for (auto word : words) {
            for (std::size_t i = 0; i < sizeof(word); ++i) {
                file.put(static_cast<char>(word & 0xff));
                word >>= 8;
            }
        }
        file.close();
        ASSERT_TRUE(file);
    }
};

TEST_F(Sosd, PrefixAndFullValidation) {
    for (const auto name : {"books64", "osm64", "wiki64", "fb64"}) {
        const auto info = findKeyset(name);
        write(name, {4, 0, 0, 1, 2});
        options.size = 3;
        EXPECT_EQ(makeKeyset(info, options), (Keyset{0, 1, 2}));
        options.size = info.uniqueKeys;
        EXPECT_THROW(makeKeyset(info, options), std::runtime_error);
    }
    const auto path = options.dataDir / "wiki64";
    EXPECT_EQ(loadSosd(path, KeyWidth::UINT64, 4, nullptr, SosdMode::FULL_DEDUP), (Keyset{0, 1, 2}));
    EXPECT_THROW(loadSosd(path, KeyWidth::UINT64, 4, nullptr, SosdMode::FULL), std::runtime_error);
}

TEST_F(Sosd, RejectMissingEmptyTruncatedAndUnsortedData) {
    const auto info = findKeyset("books64");
    options.size = 2;
    EXPECT_THROW(makeKeyset(info, options), std::runtime_error);
    write(info.name, {});
    EXPECT_THROW(makeKeyset(info, options), std::runtime_error);
    write(info.name, {2, 1});
    EXPECT_THROW(makeKeyset(info, options), std::runtime_error);
    write(info.name, {2, 2, 1});
    EXPECT_THROW(makeKeyset(info, options), std::runtime_error);
}

} // namespace
