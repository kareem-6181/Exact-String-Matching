#include "../src/matching.hpp"

#include <iostream>
#include <string>

bool check(const std::string& text, const std::string& pattern) {
    Sequence t = toCodePoints(text);
    Sequence p = toCodePoints(pattern);

    auto expected = naiveFindAll(t, p).positions;
    auto kmp = kmpSearch(t, p).positions;
    auto bmh = bmhSearch(t, p).positions;

    if (expected != kmp || expected != bmh) return false;

    std::vector<Sequence> patterns = {p};
    AhoCorasick aho;
    aho.build(patterns);
    auto found = aho.search(t, 1);
    return found[0].size() == expected.size();
}

int main() {
    int passed = 0;
    int total = 0;

    auto run = [&](const std::string& name, const std::string& text,
                   const std::string& pattern) {
        ++total;
        bool ok = check(text, pattern);
        if (ok) ++passed;
        std::cout << (ok ? "PASS: " : "FAIL: ") << name << "\n";
    };

    run("one match", "ABABCABAB", "CAB");
    run("multiple matches", "banana banana", "ana");
    run("no match", "abcdef", "xyz");
    run("pattern equals text", "hello", "hello");
    run("pattern longer than text", "hi", "hello");
    run("Arabic text", "مرحبا بالعالم مرحبا", "مرحبا");
    run("Arabic no match", "اللغة العربية", "الإنجليزية");
    run("empty text", "", "abc");

    std::cout << "\nPassed " << passed << " / " << total << " tests.\n";
    return passed == total ? 0 : 1;
}
