#pragma once

#include <string>
#include <vector>

struct TestResult {
    bool passed;
    std::string detail;  // measured error vs threshold
};

struct TestCase {
    const char* name;
    TestResult (*run)();
};

std::vector<TestCase>& test_registry();

struct TestRegistrar {
    TestRegistrar(const char* name, TestResult (*run)()) { test_registry().push_back({name, run}); }
};

#define REGISTER_TEST(fn) static TestRegistrar registrar_##fn(#fn, fn)
