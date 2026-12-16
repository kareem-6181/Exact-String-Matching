#include "matching.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

volatile std::size_t sink = 0;

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::vector<std::string> readPatterns(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::vector<std::string> patterns;
    std::string line;

    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (!line.empty())
            patterns.push_back(line);
    }

    return patterns;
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

int main() {
    std::ofstream output("results/scaling.csv");

    if (!output) {
        std::cout << "Cannot create scaling.csv\n";
        return 1;
    }

    output << "Dataset,Mode,Percent,TextLength,Algorithm,MedianMs,Matches,AuxMemoryBytes\n";

    std::vector<std::string> datasets = {
        "arabic",
        "english"
    };

    std::vector<int> percentages = {
        10, 25, 50, 75, 100
    };

    for (const auto& name : datasets) {
        std::string raw =
            readFile("datasets/" + name + ".txt");

        auto rawPatterns =
            readPatterns("datasets/" + name + "_patterns.txt");

        if (raw.empty() || rawPatterns.empty()) {
            std::cout << "Missing dataset: " << name << "\n";
            return 1;
        }

        for (const std::string mode : {"bytes", "codepoints"}) {
            Sequence fullText =
                mode == "bytes"
                ? toBytes(raw)
                : toCodePoints(raw);

            std::vector<Sequence> patterns;

            for (const auto& p : rawPatterns) {
                patterns.push_back(
                    mode == "bytes"
                    ? toBytes(p)
                    : toCodePoints(p)
                );
            }

            for (int percent : percentages) {
                std::size_t length =
                    std::max<std::size_t>(
                        1,
                        fullText.size() * percent / 100
                    );

                Sequence text(
                    fullText.begin(),
                    fullText.begin() + length
                );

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
                        << percent << ","
                        << length << ","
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

                std::size_t ahoMatches = 0;

                double searchTime = measure([&]() {
                    auto found =
                        automaton.search(text, patterns.size());

                    ahoMatches = 0;

                    for (const auto& positions : found)
                        ahoMatches += positions.size();

                    sink = sink + ahoMatches;
                });

                output
                    << name << "," << mode << ","
                    << percent << "," << length
                    << ",Aho_Build," << buildTime
                    << ",0," << automaton.memoryBytes() << "\n";

                output
                    << name << "," << mode << ","
                    << percent << "," << length
                    << ",Aho_Search," << searchTime
                    << "," << ahoMatches << ","
                    << automaton.memoryBytes() << "\n";

                output
                    << name << "," << mode << ","
                    << percent << "," << length
                    << ",Aho_Total," << buildTime + searchTime
                    << "," << ahoMatches << ","
                    << automaton.memoryBytes() << "\n";
            }
        }
    }

    std::cout << "Scaling completed.\n";
    return 0;
}