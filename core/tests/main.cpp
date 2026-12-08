#include <cstdio>

#include "test_runner.h"

std::vector<TestCase>& test_registry() {
    static std::vector<TestCase> tests;
    return tests;
}

int main() {
    int failed = 0;
    for (const TestCase& test : test_registry()) {
        TestResult result = test.run();
        std::printf("%s  %s  %s\n", result.passed ? "PASS" : "FAIL", test.name, result.detail.c_str());
        if (!result.passed) ++failed;
    }
    std::printf("%zu tests, %d failed\n", test_registry().size(), failed);
    return failed == 0 ? 0 : 1;
}
