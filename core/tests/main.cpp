#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

#include "test_runner.h"

std::vector<TestCase>& test_registry() {
    static std::vector<TestCase> tests;
    return tests;
}

// Usage: core_tests [name-filter]
int main(int argc, char** argv) {
    auto& tests = test_registry();
    std::sort(tests.begin(), tests.end(), [](const TestCase& a, const TestCase& b) { return std::strcmp(a.name, b.name) < 0; });
    int run = 0, failed = 0;
    for (const TestCase& test : tests) {
        if (argc > 1 && !std::strstr(test.name, argv[1])) continue;
        const auto start = std::chrono::steady_clock::now();
        TestResult result = test.run();
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("%s  %s  %s  [%.1f s]\n", result.passed ? "PASS" : "FAIL", test.name, result.detail.c_str(), seconds);
        ++run;
        if (!result.passed) ++failed;
    }
    std::printf("%d tests, %d failed\n", run, failed);
    return failed == 0 && run > 0 ? 0 : 1;
}
