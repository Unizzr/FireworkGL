#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <chrono>
#include <functional>
#include <iomanip>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            TestFramework::instance().addFailure(__FILE__, __LINE__, #condition, message); \
            return false; \
        } \
    } while(0)

#define TEST_ASSERT_EQUAL(expected, actual, message) \
    do { \
        if ((expected) != (actual)) { \
            std::ostringstream oss; \
            oss << message << " - Expected: " << (expected) << ", Actual: " << (actual); \
            TestFramework::instance().addFailure(__FILE__, __LINE__, #expected " == " #actual, oss.str()); \
            return false; \
        } \
    } while(0)

#define TOKENPASTE_HELPER(a, b) a##b
#define TOKENPASTE(a, b) TOKENPASTE_HELPER(a, b)

#define TEST_CATEGORY_IMPL(name, line) \
    TestCategory TOKENPASTE(_test_category_, line)(#name);

#define TEST_CATEGORY(name) \
    TEST_CATEGORY_IMPL(name, __LINE__)

#define TEST_IMPL(name, line) \
    static bool TOKENPASTE(_test_func_, line)(); \
    static TestRegistrar TOKENPASTE(_test_reg_, line)(#name, TOKENPASTE(_test_func_, line)); \
    static bool TOKENPASTE(_test_func_, line)()

#define TEST(name) \
    TEST_IMPL(name, __LINE__)

class TestFramework {
public:
    struct TestResult {
        std::string name;
        bool passed;
        std::string message;
        double durationMs;
        
        TestResult() : passed(true), durationMs(0.0) {}
        TestResult(const std::string& n) : name(n), passed(true), durationMs(0.0) {}
    };
    
    struct FailureInfo {
        std::string file;
        int line;
        std::string condition;
        std::string message;
    };

    static TestFramework& instance() {
        static TestFramework inst;
        return inst;
    }

    void setCategory(const std::string& category) {
        m_currentCategory = category;
    }

    void registerTest(const std::string& name, std::function<bool()> func) {
        m_tests.push_back({m_currentCategory, name, func});
    }

    void addFailure(const std::string& file, int line, 
                    const std::string& condition, const std::string& message) {
        FailureInfo info;
        info.file = file;
        info.line = line;
        info.condition = condition;
        info.message = message;
        m_failures.push_back(info);
    }

    void clearFailures() {
        m_failures.clear();
    }

    bool hasFailures() const {
        return !m_failures.empty();
    }

    const std::vector<FailureInfo>& getFailures() const {
        return m_failures;
    }

    void runAllTests() {
        std::cout << "========================================" << std::endl;
        std::cout << "  FireworkGL Test Suite" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        m_results.clear();
        int totalTests = 0;
        int passedTests = 0;
        std::string currentCategory;

        for (const auto& test : m_tests) {
            if (test.category != currentCategory) {
                if (!currentCategory.empty()) {
                    std::cout << std::endl;
                }
                currentCategory = test.category;
                std::cout << "[" << currentCategory << "]" << std::endl;
            }

            totalTests++;
            TestResult result(test.name);
            
            auto start = std::chrono::high_resolution_clock::now();
            
            clearFailures();
            bool testPassed = false;
            try {
                testPassed = test.func() && !hasFailures();
            } catch (const std::exception& e) {
                result.message = std::string("Exception: ") + e.what();
                testPassed = false;
            } catch (...) {
                result.message = "Unknown exception";
                testPassed = false;
            }
            
            auto end = std::chrono::high_resolution_clock::now();
            result.durationMs = std::chrono::duration<double, std::milli>(end - start).count();
            result.passed = testPassed;

            if (testPassed) {
                passedTests++;
                std::cout << "  [PASS] " << test.name 
                          << " (" << std::fixed << std::setprecision(2) << result.durationMs << "ms)" << std::endl;
            } else {
                std::cout << "  [FAIL] " << test.name << std::endl;
                for (const auto& failure : m_failures) {
                    std::cout << "         File: " << failure.file << ":" << failure.line << std::endl;
                    std::cout << "         Condition: " << failure.condition << std::endl;
                    std::cout << "         Message: " << failure.message << std::endl;
                }
                if (!result.message.empty()) {
                    std::cout << "         " << result.message << std::endl;
                }
            }
            
            m_results.push_back(result);
        }

        std::cout << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "  Test Summary" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "  Total:  " << totalTests << std::endl;
        std::cout << "  Passed: " << passedTests << std::endl;
        std::cout << "  Failed: " << (totalTests - passedTests) << std::endl;
        
        if (passedTests == totalTests) {
            std::cout << std::endl;
            std::cout << "  [SUCCESS] All tests passed!" << std::endl;
        } else {
            std::cout << std::endl;
            std::cout << "  [FAILURE] Some tests failed!" << std::endl;
        }
    }

    size_t getMemoryUsage() {
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS_EX pmc;
        GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc));
        return static_cast<size_t>(pmc.PrivateUsage);
#else
        return 0;
#endif
    }

    double getMemoryUsageMB() {
        return static_cast<double>(getMemoryUsage()) / (1024.0 * 1024.0);
    }

private:
    TestFramework() {}
    
    struct TestInfo {
        std::string category;
        std::string name;
        std::function<bool()> func;
    };

    std::string m_currentCategory;
    std::vector<TestInfo> m_tests;
    std::vector<TestResult> m_results;
    std::vector<FailureInfo> m_failures;
};

class TestCategory {
public:
    TestCategory(const std::string& name) {
        TestFramework::instance().setCategory(name);
    }
};

class TestRegistrar {
public:
    TestRegistrar(const std::string& name, std::function<bool()> func) {
        TestFramework::instance().registerTest(name, func);
    }
};

inline void printMemoryInfo(const std::string& label) {
    double memMB = TestFramework::instance().getMemoryUsageMB();
    std::cout << "    [MEM] " << label << ": " << std::fixed << std::setprecision(2) << memMB << " MB" << std::endl;
}

#endif
