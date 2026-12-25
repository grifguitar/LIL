#include "benchmark.hpp"
#include "cli.hpp"
#include "report.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char* argv[]) {
    using namespace lil::bench;
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            printHelp(std::cout);
            return 0;
        }
        const auto plan = parseOptions({argv + 1, argv + argc});
        Report report(std::cout, std::cerr);
        for (const auto& keyset : plan.keysets) {
            auto options = plan;
            if (options.input.full) {
                options.input.size = keyset.uniqueKeys;
            }
            printSettings(std::cerr, options, keyset);
            const auto keys = makeKeyset(keyset, options.input, &std::cerr);
            logInfo(&std::cerr, "Готовлю ключи для начальной загрузки");
            const auto initial = makeInitialMask(keys.size(), options.input.seed);
            const auto initialSize = static_cast<std::size_t>(std::count(initial.begin(), initial.end(), true));
            logInfo(&std::cerr, "Начальный размер индекса: ", initialSize);

            const auto write = [&](const ProfileResult& row) {
                report.write(options, keyset, initialSize, row);
            };
            runProfiles(keys, initial, options, write, &std::cerr);
        }
        std::cerr << (report.status() == 0 ? "[INFO] Бенчмарк завершён\n" : "[ERROR] Бенчмарк завершён с ошибками\n");
        return report.status();
    } catch (const std::exception& error) {
        std::cerr << "[ERROR] " << error.what() << '\n';
        return 1;
    }
}
