#include <exception>
#include <iostream>

#include "test_framework.h"

int main() {
    int failures = 0;
    for (const auto& test : mini_redis::tests::registry()) {
        try {
            test.function();
            std::cout << "[PASS] " << test.name << '\n';
        } catch (const std::exception& ex) {
            ++failures;
            std::cerr << "[FAIL] " << test.name << ": " << ex.what() << '\n';
        }
    }

    if (failures > 0) {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << mini_redis::tests::registry().size() << " test(s) passed\n";
    return 0;
}
