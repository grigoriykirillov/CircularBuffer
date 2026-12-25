#include <circular_buffer.hpp>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

struct NoDefaultConstructible {
    NoDefaultConstructible() = delete;

    NoDefaultConstructible(int) {}
};

TEST(NoDefaultConstructible, canConstruct) {
    circular_buffer<NoDefaultConstructible> buffer(1);
    buffer.push_back(NoDefaultConstructible(1));
    ASSERT_EQ(buffer.size(), 1);
}
