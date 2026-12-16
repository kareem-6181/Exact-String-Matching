#include "matching.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

volatile std::size_t sink = 0;

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

template <typename Function>
double measure(Function function) {
    std::vector<double> times;

    function();

    for (int i = 0; i < 7; i++) {
        auto start = std::chrono::steady_clock::now();

        function();

        auto end = std::chrono::steady_clock::now();

        double elapsed =
            std::chrono::duration<double, std::milli>(
                end - start
            ).count();

        times.push_back(elapsed);
    }

    std::sort(times.begin(), times.end());

    return times[times.size() / 2];
}

std::vector<Sequence> generatePatterns(
    const Sequence& text,
    std::size_t count
) {
    std::vector<Sequence> patterns;
    std::unordered_set<std::string> used;

    std::size_t stride =
        std::max<std::size_t>(1, text.size() / (count * 30 + 1));

    for (std::size_t pos = 0;
         pos + 5 <= text.size() && patterns.size() < count;
         pos += stride) {

        std::size_t length =
            5 + (patterns.size() % 8);

        if (pos + length > text.size())
            continue;

        Sequence pattern(
            text.begin() + pos,
            text.begin() + pos + length
        );

        std::string key;

        for (auto value : pattern) {
            for (int i = 0; i < 4; i++) {
                key.push_back(
                    static_cast<char>((value >> (i * 8)) & 255)
                );
            }
        }

        if (used.insert(key).second)
            patterns.push_back(pattern);
    }

    return patterns;
}

int main() {
    std::ofstream output("results/ablation.csv");

    if (!output) {
        std::cout << "Cannot create ablation.csv\n";
        return 1;
    }

    output << "Dataset,Mode,PatternCount,Algorithm,MedianMs,Matches,AuxMemoryBytes\n";

    std::vector<std::string> datasets = {
        "arabic",
        "english"
    };

    std::vector<int> patternCounts = {
        2, 10, 50, 100
    };

    for (const auto& name : datasets) {
        std::string raw =
            readFile("datasets/" + name + ".txt");

        if (raw.empty()) {
            std::cout << "Missing dataset: " << name << "\n";
            return 1;
        }

        for (const std::string mode : {"bytes", "codepoints"}) {
            Sequence text =
                mode == "bytes"
                ? toBytes(raw)
                : toCodePoints(raw);

            for (auto count : patternCounts) {
                auto patterns =
                    generatePatterns(text, count);

                if (patterns.size() != count) {
                    std::cout << "Could not generate patterns\n";
                    return 1;
                }

                auto runAlgorithm = [&](const std::string& algorithm, auto search) {
                    std::size_t matches = 0;
                    std::size_t memory = 0;

                    double time = measure([&]() {
                        matches = 0;
                        memory = 0;

                        for (const auto& pattern : patterns) {
                            auto result = search(text, pattern);

                            matches += result.positions.size();
                            memory += result.auxiliary_memory_bytes;
                        }

                        sink = sink + matches + memory;
                    });

                    output
                        << name << ","
                        << mode << ","
                        << count << ","
                        << algorithm << ","
                        << time << ","
                        << matches << ","
                        << memory << "\n";
                };

                runAlgorithm("KMP", kmpSearch);
                runAlgorithm("BMH", bmhSearch);
                runAlgorithm("std_search", standardSearch);

                AhoCorasick automaton;

                double buildTime = measure([&]() {
                    AhoCorasick temp;
                    temp.build(patterns);
                    sink = sink + temp.memoryBytes();
                });

                automaton.build(patterns);

                std::size_t matches = 0;

                double searchTime = measure([&]() {
                    auto found =
                        automaton.search(text, patterns.size());

                    matches = 0;

                    for (const auto& positions : found)
                        matches += positions.size();

                    sink = sink + matches;
                });

                output
                    << name << "," << mode << ","
                    << count << ",Aho_Build,"
                    << buildTime << ",0,"
                    << automaton.memoryBytes() << "\n";

                output
                    << name << "," << mode << ","
                    << count << ",Aho_Search,"
                    << searchTime << ","
                    << matches << ","
                    << automaton.memoryBytes() << "\n";

                output
                    << name << "," << mode << ","
                    << count << ",Aho_Total,"
                    << buildTime + searchTime << ","
                    << matches << ","
                    << automaton.memoryBytes() << "\n";
            }
        }
    }

    std::cout << "Ablation completed.\n";
    return 0;
}