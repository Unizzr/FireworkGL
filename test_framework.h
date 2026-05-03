#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <chrono>
#include <functional>
#include <iomanip>
#include <fstream>
#include <mutex>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

namespace TestLog {
    enum LogLevel {
        LVL_DEBUG = 0,
        LVL_INFO = 1,
        LVL_WARNING = 2,
        LVL_ERROR = 3
    };
    
    inline LogLevel currentLevel = LVL_INFO;
    inline bool logToFile = false;
    inline std::ofstream logFile;
    inline std::mutex logMutex;
    
    inline void initConsoleEncoding() {
#ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
#endif
    }
    
    inline void init() {
        initConsoleEncoding();
        
        logToFile = true;
        logFile.open("test_output.log", std::ios::out | std::ios::trunc);
    }
    
    inline void shutdown() {
        if (logFile.is_open()) {
            logFile.close();
        }
    }
    
    inline void setLevel(LogLevel level) {
        currentLevel = level;
    }
    
    inline const char* levelToString(LogLevel level) {
        switch (level) {
            case LVL_DEBUG:   return "DEBUG";
            case LVL_INFO:    return "INFO";
            case LVL_WARNING: return "WARN";
            case LVL_ERROR:   return "ERROR";
            default:          return "UNKNOWN";
        }
    }
    
    template<typename T>
    void log(LogLevel level, const T& message) {
        std::lock_guard<std::mutex> lock(logMutex);
        if (level < currentLevel) return;
        
        const char* prefix = levelToString(level);
        
        std::cout << "[" << prefix << "] " << message << std::endl;
        
        if (logToFile && logFile.is_open()) {
            logFile << "[" << prefix << "] " << message << std::endl;
        }
    }
}

#define LOG_DEBUG(msg) TestLog::log(TestLog::LVL_DEBUG, msg)
#define LOG_INFO(msg) TestLog::log(TestLog::LVL_INFO, msg)
#define LOG_WARN(msg) TestLog::log(TestLog::LVL_WARNING, msg)
#define LOG_ERROR(msg) TestLog::log(TestLog::LVL_ERROR, msg)

#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            std::ostringstream oss; \
            oss << message; \
            TestFramework::instance().addFailure(__FILE__, __LINE__, #condition, oss.str()); \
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
        LOG_INFO(std::string("Registering test: ") + name);
        m_tests.push_back({m_currentCategory, name, func});
    }

    void addFailure(const std::string& file, int line, 
                    const std::string& condition, const std::string& message) {
        LOG_ERROR(std::string("Test failed: ") + file + ":" + std::to_string(line));
        LOG_ERROR(std::string("  Condition: ") + condition);
        LOG_ERROR(std::string("  Message: ") + message);
        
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
        LOG_INFO("========================================");
        LOG_INFO("  FireworkGL Test Suite");
        LOG_INFO("========================================");
        LOG_INFO("");

        m_results.clear();
        int totalTests = 0;
        int passedTests = 0;
        std::string currentCategory;

        LOG_INFO(std::string("Total tests registered: ") + std::to_string(m_tests.size()));

        for (const auto& test : m_tests) {
            if (test.category != currentCategory) {
                if (!currentCategory.empty()) {
                    LOG_INFO("");
                }
                currentCategory = test.category;
                LOG_INFO("[" + currentCategory + "]");
            }

            totalTests++;
            TestResult result(test.name);
            
            LOG_INFO(std::string("Running test: ") + test.name);
            
            auto start = std::chrono::high_resolution_clock::now();
            
            clearFailures();
            bool testPassed = false;
            try {
                testPassed = test.func() && !hasFailures();
            } catch (const std::exception& e) {
                result.message = std::string("Exception: ") + e.what();
                LOG_ERROR(std::string("Exception caught: ") + e.what());
                testPassed = false;
            } catch (...) {
                result.message = "Unknown exception";
                LOG_ERROR("Unknown exception caught");
                testPassed = false;
            }
            
            auto end = std::chrono::high_resolution_clock::now();
            result.durationMs = std::chrono::duration<double, std::milli>(end - start).count();
            result.passed = testPassed;

            if (testPassed) {
                passedTests++;
                std::cout << "  [PASS] " << test.name 
                          << " (" << std::fixed << std::setprecision(2) << result.durationMs << "ms)" << std::endl;
                LOG_INFO(std::string("  [PASS] ") + test.name + 
                         " (" + std::to_string(result.durationMs) + "ms)");
            } else {
                std::cout << "  [FAIL] " << test.name << std::endl;
                LOG_ERROR(std::string("  [FAIL] ") + test.name);
                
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

        LOG_INFO("");
        LOG_INFO("========================================");
        LOG_INFO("  Test Summary");
        LOG_INFO("========================================");
        LOG_INFO("  Total:  " + std::to_string(totalTests));
        LOG_INFO("  Passed: " + std::to_string(passedTests));
        LOG_INFO("  Failed: " + std::to_string(totalTests - passedTests));
        
        if (passedTests == totalTests) {
            LOG_INFO("");
            LOG_INFO("  [SUCCESS] All tests passed!");
        } else {
            LOG_INFO("");
            LOG_INFO("  [FAILURE] Some tests failed!");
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

    const std::vector<TestResult>& getResults() const {
        return m_results;
    }

    size_t getTestCount() const {
        return m_tests.size();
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
        LOG_INFO(std::string("Setting test category: ") + name);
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
    LOG_INFO(std::string("[MEM] ") + label + ": " + 
             std::to_string(static_cast<int>(memMB * 100) / 100.0) + " MB");
}

#endif
