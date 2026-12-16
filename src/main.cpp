#include "matching.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct Dataset {
    std::string name;
    std::string text;
    std::vector<std::string> patterns;
};

struct SummaryRow {
    std::string dataset;
    std::string mode;
    std::string algorithm;
    double medianTime;
    std::size_t matches;
    std::size_t memory;
};

volatile std::size_t benchmarkSink = 0;

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);

    if (!file) {
        std::cerr << "Cannot open file: " << path << "\n";
        return {};
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

std::vector<std::string> readPatterns(const std::string& path) {
    std::vector<std::string> patterns;

    std::ifstream file(path, std::ios::binary);

    if (!file) {
        std::cerr << "Cannot open patterns file: " << path << "\n";
        return patterns;
    }

    std::string line;

    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (!line.empty()) {
            patterns.push_back(line);
        }
    }

    return patterns;
}

template <typename Function>
std::vector<double> measureRuns(Function function, int repeats) {
    std::vector<double> times;

    function();

    for (int r = 0; r < repeats; ++r) {
        auto start = std::chrono::steady_clock::now();

        function();

        auto stop = std::chrono::steady_clock::now();

        double elapsed =
            std::chrono::duration<double, std::milli>(
                stop - start
            ).count();

        times.push_back(elapsed);
    }

    return times;
}

double getMedian(std::vector<double> times) {
    std::sort(times.begin(), times.end());

    return times[times.size() / 2];
}

void saveResults(
    std::ofstream& out,
    const std::string& dataset,
    const std::string& mode,
    const std::string& algorithm,
    const std::vector<double>& times,
    std::size_t matches,
    std::size_t memory
) {
    for (std::size_t i = 0; i < times.size(); ++i) {
        out << dataset << ","
            << mode << ","
            << algorithm << ","
            << i + 1 << ","
            << std::fixed << std::setprecision(6)
            << times[i] << ","
            << matches << ","
            << memory << "\n";
    }

    out.flush();

    if (!out.good()) {
        std::cerr << "Error writing benchmark_repeats.csv\n";
        std::exit(1);
    }
}

void checkCorrectness(
    const std::string& dataset,
    const std::string& mode,
    const std::string& algorithm,
    const std::vector<std::size_t>& expected,
    const std::vector<std::size_t>& actual
) {
    if (expected != actual) {
        std::cerr
            << "\nCorrectness failure: "
            << dataset << " | "
            << mode << " | "
            << algorithm << "\n";

        std::exit(1);
    }
}

void addSummary(
    std::vector<SummaryRow>& rows,
    const std::string& dataset,
    const std::string& mode,
    const std::string& algorithm,
    const std::vector<double>& times,
    std::size_t matches,
    std::size_t memory
) {
    rows.push_back({
        dataset,
        mode,
        algorithm,
        getMedian(times),
        matches,
        memory
    });
}

int main() {

    const int repeats = 7;
    const std::size_t buildIterations = 1000;

    std::vector<SummaryRow> summaryRows;

    std::vector<Dataset> datasets = {
        {
            "arabic",
            readFile("datasets/arabic.txt"),
            readPatterns("datasets/arabic_patterns.txt")
        },
        {
            "english",
            readFile("datasets/english.txt"),
            readPatterns("datasets/english_patterns.txt")
        }
    };

    std::ofstream out("results/benchmark_repeats.csv");

    if (!out.is_open()) {
        std::cerr << "Cannot create benchmark_repeats.csv\n";
        return 1;
    }

    out << "Dataset,Mode,Algorithm,Repeat,TimeMs,Matches,AuxMemoryBytes\n";

    for (const auto& data : datasets) {

        if (data.text.empty() || data.patterns.empty()) {
            std::cerr
                << "Skipping "
                << data.name
                << ": missing dataset or patterns.\n";

            continue;
        }

        for (const std::string mode : {"bytes", "codepoints"}) {

            Sequence text =
                (mode == "bytes")
                ? toBytes(data.text)
                : toCodePoints(data.text);

            std::vector<Sequence> patterns;

            for (const auto& p : data.patterns) {
                patterns.push_back(
                    (mode == "bytes")
                    ? toBytes(p)
                    : toCodePoints(p)
                );
            }

            std::vector<std::vector<std::size_t>> expected;

            std::size_t expectedMatches = 0;

            for (const auto& p : patterns) {
                MatchResult result = naiveFindAll(text, p);

                expected.push_back(result.positions);

                expectedMatches += result.positions.size();
            }

            auto runIndividual =
                [&](const std::string& algorithm, auto searchFunction) {

                std::size_t matches = 0;
                std::size_t memory = 0;

                for (std::size_t i = 0; i < patterns.size(); ++i) {

                    MatchResult result =
                        searchFunction(text, patterns[i]);

                    checkCorrectness(
                        data.name,
                        mode,
                        algorithm,
                        expected[i],
                        result.positions
                    );

                    matches += result.positions.size();

                    memory += result.auxiliary_memory_bytes;
                }

                std::vector<double> times = measureRuns([&]() {

                    std::size_t localMatches = 0;

                    for (const auto& pattern : patterns) {
                        MatchResult result =
                            searchFunction(text, pattern);

                        localMatches += result.positions.size();
                    }

                    benchmarkSink =
                        benchmarkSink + localMatches;

                }, repeats);

                saveResults(
                    out,
                    data.name,
                    mode,
                    algorithm,
                    times,
                    matches,
                    memory
                );

                addSummary(
                    summaryRows,
                    data.name,
                    mode,
                    algorithm,
                    times,
                    matches,
                    memory
                );

                std::cout
                    << data.name << " | "
                    << mode << " | "
                    << algorithm << " | "
                    << getMedian(times) << " ms\n";
            };

            runIndividual("KMP", kmpSearch);

            runIndividual("BMH", bmhSearch);

            runIndividual("std_search", standardSearch);

            AhoCorasick automaton;

            std::vector<double> buildTimes = measureRuns([&]() {

                std::size_t localMemory = 0;

                for (std::size_t i = 0; i < buildIterations; ++i) {

                    AhoCorasick temp;

                    temp.build(patterns);

                    localMemory += temp.memoryBytes();
                }

                benchmarkSink =
                    benchmarkSink + localMemory;

            }, repeats);

            for (double& time : buildTimes) {
                time /= static_cast<double>(buildIterations);
            }

            automaton.build(patterns);

            auto found = automaton.search(text, patterns.size());

            if (found.size() != expected.size()) {
                std::cerr << "Aho-Corasick pattern count mismatch.\n";
                return 1;
            }

            std::size_t ahoMatches = 0;

            for (std::size_t i = 0; i < found.size(); ++i) {

                checkCorrectness(
                    data.name,
                    mode,
                    "Aho_Corasick",
                    expected[i],
                    found[i]
                );

                ahoMatches += found[i].size();
            }

            if (ahoMatches != expectedMatches) {
                std::cerr << "Aho-Corasick match count mismatch.\n";
                return 1;
            }

            std::size_t ahoMemory = automaton.memoryBytes();

            std::vector<double> searchTimes = measureRuns([&]() {

                auto result =
                    automaton.search(text, patterns.size());

                std::size_t localMatches = 0;

                for (const auto& positions : result) {
                    localMatches += positions.size();
                }

                benchmarkSink =
                    benchmarkSink + localMatches;

            }, repeats);

            std::vector<double> totalTimes;

            for (int i = 0; i < repeats; ++i) {
                totalTimes.push_back(
                    buildTimes[i] + searchTimes[i]
                );
            }

            saveResults(
                out,
                data.name,
                mode,
                "Aho_Corasick_Build",
                buildTimes,
                ahoMatches,
                ahoMemory
            );

            saveResults(
                out,
                data.name,
                mode,
                "Aho_Corasick_Search",
                searchTimes,
                ahoMatches,
                ahoMemory
            );

            saveResults(
                out,
                data.name,
                mode,
                "Aho_Corasick_Total",
                totalTimes,
                ahoMatches,
                ahoMemory
            );

            addSummary(
                summaryRows,
                data.name,
                mode,
                "Aho_Corasick_Build",
                buildTimes,
                ahoMatches,
                ahoMemory
            );

            addSummary(
                summaryRows,
                data.name,
                mode,
                "Aho_Corasick_Search",
                searchTimes,
                ahoMatches,
                ahoMemory
            );

            addSummary(
                summaryRows,
                data.name,
                mode,
                "Aho_Corasick_Total",
                totalTimes,
                ahoMatches,
                ahoMemory
            );

            std::cout
                << data.name << " | "
                << mode
                << " | Aho-Corasick Build: "
                << getMedian(buildTimes) << " ms\n";

            std::cout
                << data.name << " | "
                << mode
                << " | Aho-Corasick Search: "
                << getMedian(searchTimes) << " ms\n";

            std::cout
                << data.name << " | "
                << mode
                << " | Aho-Corasick Total: "
                << getMedian(totalTimes) << " ms\n";
        }
    }

    out.close();

    if (!out) {
        std::cerr << "Error closing benchmark_repeats.csv\n";
        return 1;
    }

    std::ofstream summary(
        "results/benchmark_summary.csv",
        std::ios::out | std::ios::trunc
    );

    if (!summary.is_open()) {
        std::cerr << "Cannot create benchmark_summary.csv\n";
        return 1;
    }

    summary
        << "Dataset,Mode,Algorithm,MedianTimeMs,Matches,AuxMemoryBytes\n";

    for (const auto& row : summaryRows) {
        summary
            << row.dataset << ","
            << row.mode << ","
            << row.algorithm << ","
            << std::fixed << std::setprecision(6)
            << row.medianTime << ","
            << row.matches << ","
            << row.memory << "\n";
    }

    summary.flush();

    if (!summary.good()) {
        std::cerr << "Error writing benchmark_summary.csv\n";
        return 1;
    }

    summary.close();

    std::cout
        << "\nSummary rows written: "
        << summaryRows.size() << "\n";

    std::cout << "All experiments completed successfully.\n";

    std::cout << "Results saved in results/ folder.\n";

    return 0;
}