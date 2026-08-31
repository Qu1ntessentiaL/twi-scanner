#pragma once

// Минимальный набор проверок для тестов.
//
// assert() здесь не используется намеренно: сборка по умолчанию идёт с NDEBUG,
// и тесты на assert молча проходили бы, ничего не проверяя.

#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>

namespace testing {

inline int &failureCount() {
    static int count = 0;
    return count;
}

inline void reportFailure(const char *file, const int line, const std::string &what) {
    std::cerr << file << ":" << line << ": FAILED: " << what << "\n";
    ++failureCount();
}

template <typename A, typename B>
void checkEqual(const char *file, const int line, const char *expr, const A &actual,
                const B &expected) {
    if (actual == expected)
        return;

    std::ostringstream oss;
    oss << expr << "\n  actual:   " << actual << "\n  expected: " << expected;
    reportFailure(file, line, oss.str());
}

/**
 * @brief Итог выполнения кода с перехваченными потоками вывода
 */
struct Captured {
    std::string out;
    std::string err;
};

/**
 * @brief Выполнить действие, перехватив стандартные потоки вывода и ошибок
 *
 * @note Позволяет проверять, что диагностика уходит в stderr, а данные — в stdout.
 */
inline Captured capture(const std::function<void()> &action) {
    std::ostringstream out;
    std::ostringstream err;

    auto *oldOut = std::cout.rdbuf(out.rdbuf());
    auto *oldErr = std::cerr.rdbuf(err.rdbuf());

    try {
        action();
    } catch (...) {
        std::cout.rdbuf(oldOut);
        std::cerr.rdbuf(oldErr);
        throw;
    }

    std::cout.rdbuf(oldOut);
    std::cerr.rdbuf(oldErr);
    return {out.str(), err.str()};
}

/**
 * @brief Завершить тест, напечатав итог
 * @return Код возврата для main()
 */
inline int summarize(const char *name) {
    if (failureCount() == 0) {
        std::cout << name << ": OK\n";
        return 0;
    }

    std::cerr << name << ": " << failureCount() << " check(s) failed\n";
    return 1;
}

} // namespace testing

#define TWI_CHECK(cond)                                                                            \
    do {                                                                                           \
        if (!(cond))                                                                               \
            testing::reportFailure(__FILE__, __LINE__, #cond);                                     \
    } while (false)

#define TWI_CHECK_EQ(actual, expected)                                                             \
    testing::checkEqual(__FILE__, __LINE__, #actual " == " #expected, (actual), (expected))

/// Проверить, что выражение бросает исключение указанного типа
#define TWI_CHECK_THROWS(expr, ExceptionType)                                                      \
    do {                                                                                           \
        bool threw = false;                                                                        \
        try {                                                                                      \
            (void)(expr);                                                                          \
        } catch (const ExceptionType &) {                                                          \
            threw = true;                                                                          \
        } catch (...) {                                                                            \
            testing::reportFailure(__FILE__, __LINE__,                                             \
                                   #expr " threw an unexpected exception type");                   \
            threw = true;                                                                          \
        }                                                                                          \
        if (!threw)                                                                                \
            testing::reportFailure(__FILE__, __LINE__, #expr " did not throw " #ExceptionType);    \
    } while (false)

/// Проверить, что выражение не бросает исключений
#define TWI_CHECK_NOTHROW(expr)                                                                    \
    do {                                                                                           \
        try {                                                                                      \
            (void)(expr);                                                                          \
        } catch (const std::exception &ex) {                                                       \
            testing::reportFailure(__FILE__, __LINE__, #expr " threw: " + std::string(ex.what())); \
        } catch (...) {                                                                            \
            testing::reportFailure(__FILE__, __LINE__, #expr " threw an unknown exception");       \
        }                                                                                          \
    } while (false)
