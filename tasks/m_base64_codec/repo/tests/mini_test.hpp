// Small test library used by every task. Each test prints one line:
//   PASS name
//   FAIL name: detail
// Output is flushed after each line, so a crash keeps earlier results.
#pragma once
#include <cmath>
#include <cstdio>
#include <exception>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace mini_test {
struct Case {
    const char* name;
    void (*fn)();
};
inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}
struct Register {
    Register(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};
inline int run_all() {
    int failures = 0;
    for (const Case& c : registry()) {
        try {
            c.fn();
            std::printf("PASS %s\n", c.name);
        } catch (const std::exception& e) {
            std::printf("FAIL %s: %s\n", c.name, e.what());
            ++failures;
        } catch (...) {
            std::printf("FAIL %s: unknown exception\n", c.name);
            ++failures;
        }
        std::fflush(stdout);
    }
    return failures == 0 ? 0 : 1;
}
}  // namespace mini_test

#define TEST(name)                                          \
    static void name();                                     \
    static mini_test::Register register_##name(#name, name); \
    static void name()

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::ostringstream os_;                                          \
            os_ << __FILE__ << ":" << __LINE__ << " check failed: " #cond;   \
            throw std::runtime_error(os_.str());                             \
        }                                                                    \
    } while (0)

#define CHECK_EQ(a, b)                                                       \
    do {                                                                     \
        auto a_ = (a);                                                       \
        auto b_ = (b);                                                       \
        if (!(a_ == b_)) {                                                   \
            std::ostringstream os_;                                          \
            os_ << __FILE__ << ":" << __LINE__ << " expected " #a " == " #b  \
                << ", got " << a_ << " and " << b_;                          \
            throw std::runtime_error(os_.str());                             \
        }                                                                    \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                \
    do {                                                                     \
        double a_ = (a);                                                     \
        double b_ = (b);                                                     \
        if (!(std::fabs(a_ - b_) <= (eps))) {                                \
            std::ostringstream os_;                                          \
            os_ << __FILE__ << ":" << __LINE__ << " expected " #a " near " #b \
                << ", got " << a_ << " and " << b_;                          \
            throw std::runtime_error(os_.str());                             \
        }                                                                    \
    } while (0)

#define TEST_MAIN \
    int main() { return mini_test::run_all(); }
