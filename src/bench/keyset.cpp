#include "keyset.hpp"

#include "report.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>

namespace lil::bench {
namespace {

constexpr KeysetInfo KEYSETS[]{
#define LIL_KEYSET(id, name, width, source, rows, unique) {id, name, KeyWidth::width, KeySource::source, rows, unique},
#include "keysets.def"
#undef LIL_KEYSET
};

Keyset generate(const KeysetInfo& keyset, const KeysetOptions& options) {
    switch (keyset.source) {
        case KeySource::UNIFORM:
            return generateUniform(options.size, keyset.width, options.seed);
        case KeySource::NORMAL:
            return generateNormal(options.size, keyset.width, options.seed);
        case KeySource::LOGNORMAL:
            return generateLognormal(options.size, keyset.width, options.seed);
        case KeySource::PIECEWISE_LINEAR:
            return generatePiecewiseLinear(options.segmentsFor(keyset), keyset.width, options.size, options.seed);
        case KeySource::SOSD:
            break;
    }
    throw std::invalid_argument("Expected a synthetic keyset");
}

} // namespace

KeysetInfo findKeyset(std::string_view name) {
    for (const auto& keyset : KEYSETS) {
        if (keyset.name == name) {
            return keyset;
        }
    }
    throw std::invalid_argument("Unknown keyset: " + std::string(name));
}

std::size_t KeysetOptions::segmentsFor(const KeysetInfo& keyset) const {
    if (keyset.source != KeySource::PIECEWISE_LINEAR) {
        return 0;
    }
    return segments == 0 ? std::max<std::size_t>(1, size / 2000) : segments;
}

void checkGeneratedKeyset(const KeysetInfo& keyset, const KeysetOptions& options, const Keyset& keys) {
    if (keys.empty() || keys.size() != options.size) {
        throw std::runtime_error("Expected " + std::to_string(options.size) + " generated keys, got " +
                                 std::to_string(keys.size()));
    }
    if (keyset.width == KeyWidth::UINT32 && keys.back() > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("Generated key exceeds uint32 range");
    }
    const auto requested = options.segmentsFor(keyset);
    if (requested != 0 && keys.front() != 0) {
        throw std::runtime_error("Piecewise linear keys must start at zero");
    }
    std::size_t segments = 1;
    Key previousStep = 0;
    for (std::size_t i = 1; i < keys.size(); ++i) {
        if (keys[i] <= keys[i - 1]) {
            throw std::runtime_error("Generated keys must be strictly increasing at position " + std::to_string(i));
        }
        if (requested != 0) {
            const auto step = keys[i] - keys[i - 1];
            if (i > 1 && step != previousStep) {
                ++segments;
            }
            previousStep = step;
        }
    }
    if (requested != 0 && segments != requested) {
        throw std::runtime_error("Expected " + std::to_string(requested) + " linear segments, got " +
                                 std::to_string(segments));
    }
}

Keyset makeKeyset(const KeysetInfo& keyset, const KeysetOptions& options, std::ostream* log) {
    if (keyset.source != KeySource::SOSD) {
        logInfo(log, "Генерирую набор ", keyset.name);
        auto keys = generate(keyset, options);
        checkGeneratedKeyset(keyset, options, keys);
        logInfo(log, "Сгенерировано уникальных ключей: ", keys.size());
        return keys;
    }

    auto path = options.dataDir / keyset.name;
    if (!std::filesystem::exists(path) && std::filesystem::exists(options.dataDir / keyset.legacyFile)) {
        path = options.dataDir / keyset.legacyFile;
    }
    if (!std::filesystem::exists(path)) {
        throw std::runtime_error("Missing SOSD file " + path.string() + ". Run ./download.sh " +
                                 std::string(keyset.name));
    }
    logInfo(log, "Загружаю набор ", keyset.name);
    auto mode = SosdMode::PREFIX;
    if (options.size == keyset.uniqueKeys) {
        mode = keyset.uniqueKeys == keyset.records ? SosdMode::FULL : SosdMode::FULL_DEDUP;
    }
    SosdStats stats;
    const auto limit = mode == SosdMode::PREFIX ? options.size : keyset.records;
    auto keys = loadSosd(path, keyset.width, limit, &stats, mode);
    if (log) {
        printSosdStats(*log, stats, keys.size());
    }
    if (keys.size() != options.size) {
        throw std::runtime_error("Expected " + std::to_string(options.size) + " unique keys in " + path.string() +
                                 ", got " + std::to_string(keys.size()));
    }
    return keys;
}

} // namespace lil::bench
