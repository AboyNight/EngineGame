#include "test_main.hpp"

int main() {
    int passed = 0;
    for (auto& c : tests::registry()) {
        int before = tests::failures();
        c.fn();
        if (tests::failures() == before) {
            passed++;
            std::printf("PASS %s\n", c.name.c_str());
        } else {
            std::printf("FAIL %s\n", c.name.c_str());
        }
    }
    std::printf("\n%d/%d passed, %d assertion failures\n", passed, int(tests::registry().size()),
                tests::failures());
    return tests::failures() == 0 ? 0 : 1;
}
