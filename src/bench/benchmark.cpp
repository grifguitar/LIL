#include "benchmark.hpp"

#include "process.hpp"
#include "report.hpp"

#include <stdexcept>

namespace lil::bench {

namespace {

std::vector<Result> runRepeats(const IndexFactory& createIndex,
                               const Keyset& keys,
                               const InitialMask& initial,
                               const Workload& workload,
                               std::size_t repeats,
                               std::ostream* log) {
    if (repeats == 0) {
        throw std::invalid_argument("Expected a positive number of repeats");
    }

    const std::function<Result()> run = [&] {
        return runOnce(createIndex, keys, initial, workload);
    };
    std::vector<Result> results;
    results.reserve(repeats);
    for (std::size_t i = 0; i < repeats; ++i) {
        logInfo(log, "Начинаю повтор ", i + 1, '/', repeats);
        const auto result = runInChild(run);
        if (log) {
            printRepeatResult(*log, i + 1, repeats, result);
        }
        if (!result) {
            return {};
        }
        results.push_back(*result);
    }
    return results;
}

} // namespace

void runProfiles(const Keyset& keys,
                 const InitialMask& initial,
                 const Options& options,
                 const std::function<void(ProfileResult)>& emit,
                 std::ostream* log) {
    const auto keysChecksum = keyChecksum(keys);
    const auto initialSum = initialChecksum(keys, initial);
    const auto mix = options.mixName();
    for (const auto& distribution : options.workloads) {
        logInfo(log, "Готовлю запросы: distribution=", distribution.name, " mix=", mix);
        const auto workload = generateWorkload(keys,
                                               initial,
                                               distribution.type,
                                               options.mix,
                                               options.queries,
                                               options.input.seed,
                                               options.layout,
                                               options.readMode);
        const auto queriesChecksum = queryChecksum(workload);
        if (log && options.mix == Mix::MIXED_80_10_10) {
            printAttempts(*log, workload);
        }
        for (const auto name : options.indexes) {
            logInfo(log, "Запускаю бенчмарк: index=", name, " distribution=", distribution.name, " mix=", mix);
            const auto createIndex = [name] {
                return makeIndex(name);
            };
            emit({name,
                  distribution.name,
                  runRepeats(createIndex, keys, initial, workload, options.repeats, log),
                  keysChecksum,
                  queriesChecksum,
                  initialSum,
                  workload.reads.size()});
        }
    }
}

} // namespace lil::bench
