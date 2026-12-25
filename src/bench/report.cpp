#include "report.hpp"

#include "benchmark.hpp"

#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace lil::bench {
namespace {

std::string_view layoutName(Layout layout) {
    switch (layout) {
        case Layout::SHUFFLED:
            return "shuffled";
        case Layout::LEFT:
            return "left";
        case Layout::RIGHT:
            return "right";
    }
    throw std::invalid_argument("Unknown rank layout");
}

std::string_view readName(ReadMode mode) {
    return mode == ReadMode::FIND ? "find" : "lower_bound";
}

std::string_view layoutFor(const ProfileResult& row, Layout layout) {
    return row.distribution == "uniform" ? "-" : layoutName(layout);
}

std::string metrics(std::chrono::duration<double> buildTime, double operationsPerSecond) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(3) << "build_ms=" << buildTime.count() * 1000 << std::setprecision(0)
         << " ops/s=" << operationsPerSecond;
    return text.str();
}

} // namespace

void printSettings(std::ostream& out, const Options& options, const KeysetInfo& keyset) {
    const auto& workloads = options.workloads;
    const auto profiles = workloads.size();
    if (options.keysets.size() > 1 && keyset == options.keysets.front()) {
        const auto totalProfiles = options.keysets.size() * profiles;
        const auto series = totalProfiles * options.indexes.size();
        if (series > 0 && options.repeats > std::numeric_limits<std::size_t>::max() / series) {
            throw std::invalid_argument("Too many repeats for the selected profiles");
        }
        out << "[INFO] План запуска: keysets=" << options.keysets.size() << " profiles=" << totalProfiles
            << " series=" << series << " repeats=" << series * options.repeats << '\n';
    }
    out << "[INFO] Настройки: keyset=" << keyset.name << " size=" << options.input.size;
    if (workloads.size() != 1 || workloads.front().type != Distribution::UNIFORM) {
        out << " layout=" << layoutName(options.layout);
    }
    if (const auto segments = options.input.segmentsFor(keyset)) {
        out << " segments=" << segments;
    }
    out << " queries=" << options.queries << " seed=" << options.input.seed << " repeat=" << options.repeats
        << " distribution=";
    for (std::size_t i = 0; i < workloads.size(); ++i) {
        out << (i == 0 ? "" : ",") << workloads[i].name;
    }
    out << " mix=" << options.mixName() << " read_mode=" << readName(options.readMode) << " profiles=" << profiles
        << " index=";
    const char* separator = "";
    for (const auto index : options.indexes) {
        out << separator << index;
        separator = ",";
    }
    out << '\n';
}

void printSosdStats(std::ostream& out, const SosdStats& stats, std::size_t count) {
    logInfo(&out, "Обработано записей: ", stats.processedRecords, " из ", stats.totalRecords);
    logInfo(&out, "Прочитано уникальных ключей: ", count);
    logInfo(&out, "Пропущено дубликатов: ", stats.processedRecords - count);
    if (stats.processedRecords < stats.totalRecords) {
        logInfo(&out, "Загружен только префикс файла");
    }
}

void printAttempts(std::ostream& out, const Workload& workload) {
    logInfo(&out,
            "Подготовлено попыток: ",
            readName(workload.readMode),
            "=",
            workload.reads.size(),
            " insert=",
            workload.inserts.size(),
            " remove=",
            workload.removes.size());
}

void printRepeatResult(std::ostream& log,
                       std::size_t number,
                       std::size_t repeats,
                       const std::optional<Result>& result) {
    if (result && result->hasMeasurement()) {
        logInfo(&log,
                "Повтор ",
                number,
                '/',
                repeats,
                " OK ",
                metrics(result->buildTime, static_cast<double>(result->queryCount) / result->queryTime.count()));
        return;
    }
    log << "[ERROR] Повтор " << number << '/' << repeats << ": ";
    if (!result) {
        log << "нет результата дочернего процесса\n";
    } else {
        log << (result->valid ? "некорректный замер\n" : "не совпал итоговый размер индекса\n");
    }
}

namespace {

constexpr auto CSV_HEADER =
        "keyset,size,initial,queries,seed,segments,distribution,mix,layout,index,repeat,repeats,status,"
        "build_s,query_s,final_size,keys_checksum,queries_checksum,initial_checksum,read_mode,reads\n";

void printCsv(std::ostream& out,
              const Options& options,
              const KeysetInfo& keyset,
              std::size_t initialSize,
              const ProfileResult& row,
              std::size_t number,
              const Result& result,
              bool ok) {
    const auto& input = options.input;
    const auto mode = options.readMode;
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << keyset.name << ',' << input.size << ','
        << initialSize << ',' << options.queries << ',' << input.seed << ',' << input.segmentsFor(keyset) << ','
        << row.distribution << ',' << options.mixName() << ',' << layoutFor(row, options.layout) << ',' << row.index
        << ',' << number << ',' << options.repeats << ',' << (ok ? "OK" : "ERROR") << ',' << result.buildTime.count()
        << ',' << result.queryTime.count() << ',' << result.finalSize << ',' << row.keysChecksum << ','
        << row.queriesChecksum << ',' << row.initialChecksum << ',' << readName(mode) << ',' << row.readCount << '\n';
}

} // namespace

void Report::write(const Options& options,
                   const KeysetInfo& keyset,
                   std::size_t initialSize,
                   const ProfileResult& row) {
    if (!started) {
        out << CSV_HEADER;
        started = true;
    }

    const bool complete = !row.repeats.empty() && row.repeats.size() == options.repeats;
    bool ok = complete;
    if (complete) {
        for (std::size_t i = 0; i < row.repeats.size(); ++i) {
            const auto& result = row.repeats[i];
            const bool valid = result.hasMeasurement() && result.queryCount == options.queries &&
                               row.readCount <= result.queryCount && result.finalSize <= options.input.size;
            ok = ok && valid;
            printCsv(out, options, keyset, initialSize, row, i + 1, result, valid);
        }
    } else {
        printCsv(out, options, keyset, initialSize, row, 0, {}, false);
    }
    const auto medians = ok ? calculateMedians(row.repeats) : std::nullopt;
    if (medians) {
        logInfo(&log,
                row.index,
                " OK  Медиана  ",
                metrics(medians->buildTime, medians->operationsPerSecond),
                " final_size=",
                row.repeats.front().finalSize);
    } else {
        log << "[ERROR] " << row.index << " — неполная или некорректная серия\n";
    }
    out.flush();
    failed = failed || !medians || !out;
}

int Report::status() const {
    return started && !failed ? 0 : 1;
}

} // namespace lil::bench
