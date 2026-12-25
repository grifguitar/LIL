#include "cli.hpp"

#include "help.hpp"

#include <algorithm>
#include <charconv>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string>

namespace lil::bench {
namespace {

template <class T> T parseNumber(std::string_view option, std::string_view value) {
    T number{};
    const auto begin = value.data();
    const auto end = begin + value.size();
    const auto [ptr, error] = std::from_chars(begin, end, number);
    if (error != std::errc{} || ptr != end || (number == 0 && option != "--seed")) {
        throw std::invalid_argument("Invalid value for " + std::string(option) + ": " + std::string(value));
    }
    return number;
}

std::string_view optionName(std::string_view option) {
    if (option == "-i") {
        return "--index";
    }
    if (option == "-k") {
        return "--keyset";
    }
    if (option == "-w") {
        return "--workload";
    }
    return option;
}

template <class T, class Resolve>
std::vector<T> parseList(std::string_view option, std::string_view value, Resolve resolve) {
    std::vector<T> selected;
    while (true) {
        const auto comma = value.find(',');
        const auto name = value.substr(0, comma);
        if (name.empty()) {
            throw std::invalid_argument("Empty element in " + std::string(option));
        }
        const auto item = resolve(name);
        if (std::find(selected.begin(), selected.end(), item) != selected.end()) {
            throw std::invalid_argument("Duplicate value for " + std::string(option) + ": " + std::string(name));
        }
        selected.push_back(item);
        if (comma == std::string_view::npos) {
            return selected;
        }
        value.remove_prefix(comma + 1);
    }
}

std::vector<std::string_view> parseIndexes(std::string_view value) {
    const auto available = availableIndexes();
    return parseList<std::string_view>("--index", value, [&](std::string_view name) {
        const auto it = std::find(available.begin(), available.end(), name);
        if (it == available.end()) {
            throw std::invalid_argument("Unknown index: " + std::string(name));
        }
        return *it;
    });
}

DistributionInfo findWorkload(std::string_view name) {
    for (const auto& entry : DISTRIBUTION_NAMES) {
        if (entry.name == name || entry.shortName == name) {
            return entry;
        }
    }
    throw std::invalid_argument("Unknown workload: " + std::string(name));
}

void applyFlags(Options& options, const std::set<std::string_view>& seen) {
    if (seen.count("--full")) {
        if (seen.count("--size") || seen.count("--queries")) {
            throw std::invalid_argument("--full cannot be combined with --size or --queries");
        }
        options.input.full = true;
        options.input.size = KeysetOptions::FULL_SIZE;
    }
    if (options.input.segments != 0 &&
        std::none_of(options.keysets.begin(), options.keysets.end(), [](const auto& keyset) {
            return keyset.source == KeySource::PIECEWISE_LINEAR;
        })) {
        throw std::invalid_argument("--segments is only supported for piecewise_linear");
    }
    if (!seen.count("--queries")) {
        options.queries = options.input.size / 2;
    }
    if (options.queries == 0) {
        throw std::invalid_argument("Expected at least one operation. Use --queries for a single key");
    }
    if (options.mix == Mix::MIXED_80_10_10 && options.queries % 10 != 0) {
        throw std::invalid_argument("--queries must be a multiple of 10 for 80-10-10");
    }
}

Layout parseLayout(std::string_view value) {
    if (value == "left") {
        return Layout::LEFT;
    }
    if (value == "right") {
        return Layout::RIGHT;
    }
    if (value == "shuffled") {
        return Layout::SHUFFLED;
    }
    throw std::invalid_argument("Expected --layout shuffled, left or right");
}

} // namespace

void printHelp(std::ostream& out) {
    out << HELP_TEXT;
}

Options parseOptions(const std::vector<std::string_view>& args) {
    Options options;
    options.input.dataDir = LIL_DEFAULT_DATA_DIR;
    std::string_view keysets = "uniform32";
    std::string_view workloads = "uniform";
    std::string_view indexes;
    std::set<std::string_view> seen;
    for (std::size_t i = 0; i < args.size();) {
        const auto flag = args[i++];
        const auto option = optionName(flag);
        if (!seen.insert(option).second) {
            throw std::invalid_argument("Duplicate option: " + std::string(flag));
        }
        const auto value = [&] {
            if (i == args.size() || args[i].empty() || args[i].substr(0, 2) == "--" || optionName(args[i]) != args[i]) {
                throw std::invalid_argument("Missing value for " + std::string(flag));
            }
            return args[i++];
        };
        if (option == "--keyset") {
            keysets = value();
        } else if (option == "--index") {
            indexes = value();
        } else if (option == "--workload") {
            workloads = value();
        } else if (option == "--layout") {
            options.layout = parseLayout(value());
        } else if (option == "--size") {
            options.input.size = parseNumber<std::size_t>(option, value());
        } else if (option == "--queries") {
            options.queries = parseNumber<std::size_t>(option, value());
        } else if (option == "--seed") {
            options.input.seed = parseNumber<std::uint64_t>(option, value());
        } else if (option == "--segments") {
            options.input.segments = parseNumber<std::size_t>(option, value());
        } else if (option == "--mixed") {
            options.mix = Mix::MIXED_80_10_10;
        } else if (option == "--lower-bound") {
            options.readMode = ReadMode::LOWER_BOUND;
        } else if (option == "--no-repeats") {
            options.repeats = 1;
        } else if (option != "--full") {
            throw std::invalid_argument("Unknown option: " + std::string(flag));
        }
    }

    options.keysets = parseList<KeysetInfo>("--keyset", keysets, findKeyset);
    applyFlags(options, seen);
    options.workloads = parseList<DistributionInfo>("--workload", workloads, findWorkload);
    if (indexes.empty()) {
        const auto available = availableIndexes();
        for (const auto name : {"btree", "alex", "student"}) {
            if (std::find(available.begin(), available.end(), name) != available.end()) {
                options.indexes.emplace_back(name);
            }
        }
    } else {
        options.indexes = parseIndexes(indexes);
    }
    return options;
}

} // namespace lil::bench
