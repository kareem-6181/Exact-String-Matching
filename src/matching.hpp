#ifndef MATCHING_HPP
#define MATCHING_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

using Sequence = std::vector<std::uint32_t>;

struct MatchResult {
    std::vector<std::size_t> positions;
    std::size_t auxiliary_memory_bytes = 0;
};

inline MatchResult kmpSearch(const Sequence& text, const Sequence& pattern) {
    MatchResult result;

    if (pattern.empty() || text.empty() || pattern.size() > text.size())
        return result;

    std::vector<std::size_t> lps(pattern.size(), 0);

    std::size_t len = 0;

    for (std::size_t i = 1; i < pattern.size();) {
        if (pattern[i] == pattern[len]) {
            lps[i++] = ++len;
        } else if (len != 0) {
            len = lps[len - 1];
        } else {
            lps[i++] = 0;
        }
    }

    std::size_t i = 0;
    std::size_t j = 0;

    while (i < text.size()) {
        if (text[i] == pattern[j]) {
            ++i;
            ++j;

            if (j == pattern.size()) {
                result.positions.push_back(i - j);
                j = lps[j - 1];
            }
        } else if (j != 0) {
            j = lps[j - 1];
        } else {
            ++i;
        }
    }

    result.auxiliary_memory_bytes =
        lps.capacity() * sizeof(std::size_t);

    return result;
}

inline MatchResult bmhSearch(const Sequence& text, const Sequence& pattern) {
    MatchResult result;

    if (pattern.empty() || text.empty() || pattern.size() > text.size())
        return result;

    std::unordered_map<std::uint32_t, std::size_t> shift;

    const std::size_t m = pattern.size();

    for (std::size_t i = 0; i + 1 < m; ++i) {
        shift[pattern[i]] = m - 1 - i;
    }

    std::size_t pos = 0;

    while (pos <= text.size() - m) {
        std::size_t j = m - 1;

        while (text[pos + j] == pattern[j]) {
            if (j == 0) {
                result.positions.push_back(pos);
                break;
            }

            --j;
        }

        auto it = shift.find(text[pos + m - 1]);

        std::size_t step =
            (it == shift.end()) ? m : it->second;

        if (step == 0) step = 1;

        pos += step;
    }

    result.auxiliary_memory_bytes =
        shift.size() *
        (sizeof(std::uint32_t) + sizeof(std::size_t) + 2 * sizeof(void*));

    return result;
}

inline MatchResult standardSearch(
    const Sequence& text,
    const Sequence& pattern
) {
    MatchResult result;

    if (pattern.empty() || pattern.size() > text.size())
        return result;

    auto current = text.begin();

    while (current != text.end()) {
        auto found = std::search(
            current,
            text.end(),
            pattern.begin(),
            pattern.end()
        );

        if (found == text.end())
            break;

        result.positions.push_back(
            static_cast<std::size_t>(found - text.begin())
        );

        current = found + 1;
    }

    return result;
}

inline MatchResult naiveFindAll(
    const Sequence& text,
    const Sequence& pattern
) {
    MatchResult result;

    if (pattern.empty() || pattern.size() > text.size())
        return result;

    for (std::size_t start = 0;
         start + pattern.size() <= text.size();
         ++start) {

        if (std::equal(
            pattern.begin(),
            pattern.end(),
            text.begin() + start
        )) {
            result.positions.push_back(start);
        }
    }

    return result;
}

class AhoCorasick {

    struct Node {
        std::unordered_map<std::uint32_t, int> next;
        int failure = 0;
        std::vector<int> output;
    };

    std::vector<Node> nodes;
    std::vector<std::size_t> patternLengths;

public:

    AhoCorasick() : nodes(1) {}

    void build(const std::vector<Sequence>& patterns) {

        nodes.clear();
        nodes.emplace_back();

        patternLengths.assign(patterns.size(), 0);

        for (std::size_t id = 0; id < patterns.size(); ++id) {

            if (patterns[id].empty())
                continue;

            patternLengths[id] = patterns[id].size();

            int state = 0;

            for (std::uint32_t symbol : patterns[id]) {

                auto it = nodes[state].next.find(symbol);

                if (it == nodes[state].next.end()) {

                    int newState = static_cast<int>(nodes.size());

                    nodes[state].next[symbol] = newState;

                    nodes.emplace_back();

                    state = newState;

                } else {

                    state = it->second;
                }
            }

            nodes[state].output.push_back(static_cast<int>(id));
        }

        std::queue<int> q;

        for (const auto& edge : nodes[0].next) {
            nodes[edge.second].failure = 0;
            q.push(edge.second);
        }

        while (!q.empty()) {

            int current = q.front();
            q.pop();

            for (const auto& edge : nodes[current].next) {

                std::uint32_t symbol = edge.first;
                int child = edge.second;

                int failureState = nodes[current].failure;

                while (
                    failureState != 0 &&
                    nodes[failureState].next.find(symbol)
                        == nodes[failureState].next.end()
                ) {
                    failureState = nodes[failureState].failure;
                }

                auto it = nodes[failureState].next.find(symbol);

                if (
                    it != nodes[failureState].next.end() &&
                    it->second != child
                ) {
                    nodes[child].failure = it->second;
                } else {
                    nodes[child].failure = 0;
                }

                const auto& inherited =
                    nodes[nodes[child].failure].output;

                nodes[child].output.insert(
                    nodes[child].output.end(),
                    inherited.begin(),
                    inherited.end()
                );

                q.push(child);
            }
        }
    }

    std::vector<std::vector<std::size_t>> search(
        const Sequence& text,
        std::size_t patternCount
    ) const {

        std::vector<std::vector<std::size_t>> found(patternCount);

        int state = 0;

        for (std::size_t i = 0; i < text.size(); ++i) {

            std::uint32_t symbol = text[i];

            while (
                state != 0 &&
                nodes[state].next.find(symbol) == nodes[state].next.end()
            ) {
                state = nodes[state].failure;
            }

            auto it = nodes[state].next.find(symbol);

            if (it != nodes[state].next.end())
                state = it->second;

            for (int id : nodes[state].output) {

                std::size_t patternId = static_cast<std::size_t>(id);

                std::size_t length = patternLengths[patternId];

                if (length > 0 && i + 1 >= length) {
                    found[patternId].push_back(i + 1 - length);
                }
            }
        }

        return found;
    }

    std::size_t memoryBytes() const {

        std::size_t bytes =
            nodes.capacity() * sizeof(Node);

        bytes += patternLengths.capacity() * sizeof(std::size_t);

        for (const auto& node : nodes) {

            bytes += node.next.size() *
                (sizeof(std::uint32_t) + sizeof(int) + 2 * sizeof(void*));

            bytes += node.output.capacity() * sizeof(int);
        }

        return bytes;
    }
};

inline Sequence toBytes(const std::string& input) {

    Sequence result;

    result.reserve(input.size());

    for (unsigned char c : input)
        result.push_back(c);

    return result;
}

inline Sequence toCodePoints(const std::string& input) {

    Sequence result;

    for (std::size_t i = 0; i < input.size();) {

        unsigned char c =
            static_cast<unsigned char>(input[i]);

        std::uint32_t value = 0;
        std::size_t length = 0;

        if (c <= 0x7F) {
            value = c;
            length = 1;
        } else if ((c & 0xE0) == 0xC0) {
            value = c & 0x1F;
            length = 2;
        } else if ((c & 0xF0) == 0xE0) {
            value = c & 0x0F;
            length = 3;
        } else if ((c & 0xF8) == 0xF0) {
            value = c & 0x07;
            length = 4;
        } else {
            result.push_back(0xFFFD);
            ++i;
            continue;
        }

        if (i + length > input.size()) {
            result.push_back(0xFFFD);
            break;
        }

        bool valid = true;

        for (std::size_t j = 1; j < length; ++j) {

            unsigned char next =
                static_cast<unsigned char>(input[i + j]);

            if ((next & 0xC0) != 0x80) {
                valid = false;
                break;
            }

            value = (value << 6) | (next & 0x3F);
        }

        if (!valid) {
            result.push_back(0xFFFD);
            ++i;
        } else {
            result.push_back(value);
            i += length;
        }
    }

    return result;
}

#endif
