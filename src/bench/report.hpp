#pragma once

#include <cstddef>
#include <optional>
#include <ostream>

namespace lil::bench {

struct KeysetInfo;
struct Options;
struct ProfileResult;
struct Result;
struct SosdStats;
struct Workload;

template <class... Args> void logInfo(std::ostream* log, const Args&... args) {
    if (log) {
        ((*log << "[INFO] ") << ... << args) << '\n';
    }
}

void printSettings(std::ostream& out, const Options& options, const KeysetInfo& keyset);
void printSosdStats(std::ostream& out, const SosdStats& stats, std::size_t count);
void printAttempts(std::ostream& out, const Workload& workload);
void printRepeatResult(std::ostream& log, std::size_t number, std::size_t repeats, const std::optional<Result>& result);

class Report {
public:
    Report(std::ostream& out, std::ostream& log) : out(out), log(log) {}
    void write(const Options& options, const KeysetInfo& keyset, std::size_t initialSize, const ProfileResult& row);
    int status() const;

private:
    std::ostream& out;
    std::ostream& log;
    bool started = false;
    bool failed = false;
};

} // namespace lil::bench
