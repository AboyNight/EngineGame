// Minimal test harness (no external dependency)
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace tests {
struct Case {
    std::string name;
    std::function<void()> fn;
};
inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}
inline int& failures() {
    static int f = 0;
    return f;
}
struct Registrar {
    Registrar(const std::string& name, std::function<void()> fn) {
        registry().push_back({name, std::move(fn)});
    }
};
inline void check(bool cond, const std::string& what, const char* file, int line) {
    if (!cond) {
        failures()++;
        std::printf("  FAIL %s:%d  %s\n", file, line, what.c_str());
    }
}
} // namespace tests

#define TEST(name)                                                        \
    static void test_##name();                                            \
    static tests::Registrar reg_##name(#name, test_##name);               \
    static void test_##name()

#define CHECK(cond) tests::check((cond), #cond, __FILE__, __LINE__)
#define CHECK_EQ(a, b) tests::check((a) == (b), #a " == " #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps) tests::check(std::fabs((a) - (b)) < (eps), #a " ~ " #b, __FILE__, __LINE__)

