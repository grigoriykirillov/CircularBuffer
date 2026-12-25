#include <circular_buffer.hpp>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <limits>
#include <stdexcept>
#include <string>

template <typename T>
class CircularBufferIntTest : public testing::Test {};

using CircularBufferIntTypes = testing::Types<
    circular_buffer<int, false>
    #ifdef RUN_EXT_TESTS
    , circular_buffer<int, true>
    #endif
>;
TYPED_TEST_SUITE(CircularBufferIntTest, CircularBufferIntTypes, );

template <typename T>
class CircularBufferStringTest : public testing::Test {};

using CircularBufferStringTypes = testing::Types<
    circular_buffer<std::string, false>
    #ifdef RUN_EXT_TESTS
    , circular_buffer<std::string, true>
    #endif
>;
TYPED_TEST_SUITE(CircularBufferStringTest, CircularBufferStringTypes, );

TYPED_TEST(CircularBufferIntTest, alternatingPush) {
    TypeParam cb(6);

    for (int i = 0; i < 6; ++i) {
        if (i % 2 == 0) {
            cb.push_back(i);
        } else {
            cb.push_front(i);
        }
    }

    EXPECT_EQ(cb.front(), 5);
    EXPECT_EQ(cb.back(), 4);
    EXPECT_THAT(cb, testing::ElementsAre(5, 3, 1, 0, 2, 4));
}

TYPED_TEST(CircularBufferStringTest, compareStringsByValue) {
    TypeParam cb(3);
    cb.push_back("aaa");
    cb.push_back("bbb");
    cb.push_back("ccc");
    TypeParam other = {"aaa", "bbb", "ccc"};

    EXPECT_EQ(cb, other);
    other.back() = "ddd";
    EXPECT_NE(cb, other);
    EXPECT_LT(cb, other);
}

TYPED_TEST(CircularBufferIntTest, simplePopTest) {
    TypeParam cb(5);

    cb.push_back(1);
    cb.push_back(2);
    cb.push_back(3);

    cb.push_front(4);
    cb.push_front(5);

    cb.pop_back();
    cb.pop_front();

    ASSERT_THAT(cb, testing::ElementsAre(4, 1, 2));
}

TYPED_TEST(CircularBufferIntTest, popFromEmpty) {
    TypeParam cb(1);
    cb.push_back(1);
    cb.pop_back();

    EXPECT_THROW(cb.pop_back(), std::logic_error);
    EXPECT_THROW(cb.pop_front(), std::logic_error);
}

TYPED_TEST(CircularBufferIntTest, clearAndReuse) {
    TypeParam cb(5);
    EXPECT_TRUE(cb.empty());
    EXPECT_EQ(cb.size(), 0);

    cb.push_front(1);
    cb.push_back(2);
    EXPECT_FALSE(cb.empty());
    EXPECT_EQ(cb.size(), 2);

    cb.clear();
    EXPECT_TRUE(cb.empty());
    EXPECT_EQ(cb.capacity(), 5);
    cb.push_back(3);
    EXPECT_THAT(cb, testing::ElementsAre(3));
}

TYPED_TEST(CircularBufferIntTest, eraseOneElement) {
    TypeParam cb = {1, 2, 3, 4, 5};

    cb.erase(cb.cbegin() + 2);

    ASSERT_THAT(cb, testing::ElementsAre(1, 2, 4, 5));
}

TYPED_TEST(CircularBufferIntTest, eraseSequence) {
    TypeParam cb(5);
    cb.push_front(3);
    cb.insert(cb.end(), {1, 0, 2, 4});

    auto next = cb.erase(cb.cbegin() + 1, cb.cend() - 1);
    EXPECT_EQ(next, cb.begin() + 1);
    EXPECT_THAT(cb, testing::ElementsAre(3, 4));

    EXPECT_EQ(cb.erase(next, next), next);
    EXPECT_THROW(cb.erase(cb.end(), cb.begin()), std::out_of_range);
    EXPECT_THROW(cb.erase(typename TypeParam::const_iterator{}), std::out_of_range);
    EXPECT_THAT(cb, testing::ElementsAre(3, 4));
}

TYPED_TEST(CircularBufferIntTest, nValues) {
    TypeParam cb(5);

    cb.assign(5, 10);

    ASSERT_THAT(cb, testing::ElementsAre(10, 10, 10, 10, 10));
}

TYPED_TEST(CircularBufferIntTest, assignIterator) {
    TypeParam cb(5);
    int v[] = {1, 2, 3, 4, 5};

    cb.push_front(9);
    cb.assign(v + 1, v + 4);

    ASSERT_THAT(cb, testing::ElementsAre(2, 3, 4));
}

TYPED_TEST(CircularBufferIntTest, initializerList) {
    TypeParam cb = {5, 4, 3, 2, 1};

    cb.assign({1, 2, 3, 4, 5});

    ASSERT_THAT(cb, testing::ElementsAre(1, 2, 3, 4, 5));
}

TYPED_TEST(CircularBufferIntTest, checkedAccess) {
    TypeParam cb(4);
    cb.push_front(1);
    cb.push_back(2);
    cb.at(1) = 3;
    const auto& view = cb;

    EXPECT_EQ(view.at(1), 3);
    EXPECT_THROW(cb.at(cb.size()), std::out_of_range);
    EXPECT_THROW(view.at(view.size()), std::out_of_range);
}

TYPED_TEST(CircularBufferIntTest, maxSize) {
    TypeParam cb;
    ASSERT_LT(cb.max_size(), std::numeric_limits<std::size_t>::max());
    EXPECT_THROW(TypeParam(cb.max_size() + 1), std::length_error);
}

TYPED_TEST(CircularBufferIntTest, equalityIgnoresStorageLayout) {
    TypeParam wrapped(6);
    wrapped.push_front(1);
    wrapped.push_back(2);
    wrapped.push_back(3);
    TypeParam linear;
    linear = {1, 2, 3};

    ASSERT_NE(wrapped.capacity(), linear.capacity());
    EXPECT_EQ(wrapped, linear);
    EXPECT_FALSE(wrapped != linear);
    linear.back() = 4;
    EXPECT_NE(wrapped, linear);
    EXPECT_FALSE(wrapped == linear);
}

TYPED_TEST(CircularBufferIntTest, lexicographicalOrder) {
    const TypeParam empty;
    const TypeParam prefix = {1, 2};
    const TypeParam longer = {1, 2, 9};
    const TypeParam larger = {1, 3};
    const TypeParam equal = {1, 2};

    EXPECT_EQ(empty, TypeParam{});
    EXPECT_LT(empty, prefix);
    EXPECT_NE(prefix, longer);
    EXPECT_LT(prefix, longer);
    EXPECT_GT(larger, longer);
    EXPECT_LE(prefix, equal);
    EXPECT_GE(prefix, equal);
    EXPECT_FALSE(prefix < equal);
    EXPECT_FALSE(prefix > equal);
    EXPECT_FALSE(larger <= longer);
    EXPECT_FALSE(longer >= larger);
}
