#pragma once

#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mini_redis::tests {

struct TestCase {
    std::string name;
    std::function<void()> function;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

class TestRegistrar {
public:
    TestRegistrar(std::string name, std::function<void()> function) {
        registry().push_back(TestCase{std::move(name), std::move(function)});
    }
};

class AssertionFailure : public std::runtime_error {
public:
    explicit AssertionFailure(const std::string& message) : std::runtime_error(message) {}
};

template <typename Left, typename Right>
inline void expect_equal(const Left& left, const Right& right, const std::string& expression) {
    if (!(left == right)) {
        std::ostringstream output;
        output << "EXPECT_EQ failed: " << expression;
        throw AssertionFailure(output.str());
    }
}

inline void expect_true(bool value, const std::string& expression) {
    if (!value) {
        throw AssertionFailure("EXPECT_TRUE failed: " + expression);
    }
}

inline void expect_false(bool value, const std::string& expression) {
    if (value) {
        throw AssertionFailure("EXPECT_FALSE failed: " + expression);
    }
}

}  // namespace mini_redis::tests

#define TEST(name)                                                                         \
    void name();                                                                           \
    static ::mini_redis::tests::TestRegistrar name##_registrar(#name, name);              \
    void name()

#define EXPECT_EQ(left, right)                                                             \
    ::mini_redis::tests::expect_equal((left), (right), #left " == " #right)

#define EXPECT_TRUE(value)                                                                 \
    ::mini_redis::tests::expect_true((value), #value)

#define EXPECT_FALSE(value)                                                                \
    ::mini_redis::tests::expect_false((value), #value)
