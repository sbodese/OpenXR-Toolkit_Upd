// MIT License
//
// Copyright(c) 2022-2023 Matthieu Bucchianeri
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#pragma once

// Minimal, dependency-free test harness: TEST_CASE registers a test, CHECK/CHECK_EQ record failures.

#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace unittest {

    struct TestCase {
        const char* name;
        std::function<void()> body;
    };

    inline std::vector<TestCase>& Registry() {
        static std::vector<TestCase> tests;
        return tests;
    }

    inline int& FailureCount() {
        static int failures = 0;
        return failures;
    }

    struct Registrar {
        Registrar(const char* name, std::function<void()> body) {
            Registry().push_back({name, std::move(body)});
        }
    };

    inline void ReportFailure(const char* file, int line, const std::string& message) {
        FailureCount()++;
        std::printf("  FAILED %s(%d): %s\n", file, line, message.c_str());
    }

    template <typename A, typename B>
    void CheckEqual(const A& actual, const B& expected, const char* actualExpr, const char* file, int line) {
        if (!(actual == expected)) {
            std::ostringstream message;
            message << actualExpr << " == " << actual << ", expected " << expected;
            ReportFailure(file, line, message.str());
        }
    }

    inline int RunAll() {
        int failedTests = 0;
        for (const auto& test : Registry()) {
            const int before = FailureCount();
            test.body();
            const bool passed = FailureCount() == before;
            std::printf("[%s] %s\n", passed ? "PASS" : "FAIL", test.name);
            failedTests += passed ? 0 : 1;
        }
        std::printf("\n%zu tests, %d failed\n", Registry().size(), failedTests);
        return failedTests ? 1 : 0;
    }

} // namespace unittest

#define UNITTEST_CONCAT_(a, b) a##b
#define UNITTEST_CONCAT(a, b) UNITTEST_CONCAT_(a, b)

#define TEST_CASE(name)                                                                                                \
    static void UNITTEST_CONCAT(test_fn_, __LINE__)();                                                                 \
    static const unittest::Registrar UNITTEST_CONCAT(test_reg_, __LINE__)(name, UNITTEST_CONCAT(test_fn_, __LINE__));  \
    static void UNITTEST_CONCAT(test_fn_, __LINE__)()

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            unittest::ReportFailure(__FILE__, __LINE__, "CHECK(" #expr ")");                                           \
        }                                                                                                              \
    } while (0)

#define CHECK_EQ(actual, expected) unittest::CheckEqual((actual), (expected), #actual, __FILE__, __LINE__)
