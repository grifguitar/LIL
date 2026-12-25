#include "reference.hpp"

namespace lil::tests {

TEST_P(IndexTest, Stress) {
    constexpr std::size_t KEY_COUNT = 2'000'000;
    constexpr std::size_t QUERY_COUNT = 1'000'000;
    constexpr std::uint64_t SEED = 1866;

    const auto keys = generateUniform(KEY_COUNT, KeyWidth::UINT64, SEED);
    ASSERT_NO_FATAL_FAILURE(initialize(makeEntries(keys, makeInitialMask(KEY_COUNT, SEED))));
    ASSERT_EQ(index->size(), KEY_COUNT / 2);

    enum class Action : std::uint8_t { FIND, BOUND, INSERT, REMOVE };
    std::vector<Action> actions;
    actions.reserve(QUERY_COUNT);
    actions.insert(actions.end(), QUERY_COUNT * 4 / 10, Action::FIND);
    actions.insert(actions.end(), QUERY_COUNT * 4 / 10, Action::BOUND);
    actions.insert(actions.end(), QUERY_COUNT / 10, Action::INSERT);
    actions.insert(actions.end(), QUERY_COUNT / 10, Action::REMOVE);
    auto shuffle = makeRandom(SEED, RandomStream::OPERATIONS);
    std::shuffle(actions.begin(), actions.end(), shuffle);
    auto random = makeRandom(SEED, RandomStream::RANKS);

    for (std::size_t i = 0; i < actions.size(); ++i) {
        const auto key = keys[uniformPosition(keys.size(), random)];
        const auto value = random();
        switch (actions[i]) {
            case Action::FIND:
                checkFind(key);
                break;
            case Action::BOUND:
                checkBound(key);
                break;
            case Action::INSERT:
                mutate(Operation::INSERT, key, value);
                break;
            case Action::REMOVE:
                mutate(Operation::REMOVE, key, 0);
                break;
        }
        if (HasFatalFailure()) {
            FAIL() << "seed=" << SEED << " step=" << i << " key=" << key << " value=" << value;
        }
    }

    ASSERT_EQ(index->size(), reference.size());
    for (const auto key : keys) {
        check(key);
        if (HasFatalFailure()) {
            FAIL() << "final state, seed=" << SEED << " key=" << key;
        }
    }
}

} // namespace lil::tests
