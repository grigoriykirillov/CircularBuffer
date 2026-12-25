#include <circular_buffer.hpp>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

namespace {

using Buffer = circular_buffer<int, true>;

Buffer wrappedBuffer(size_t capacity) {
    Buffer cb(capacity);
    cb.push_back(0);
    cb.push_front(1);
    cb.push_back(2);
    cb.push_front(3);
    cb.push_back(4);
    return cb;
}

TEST(ExtendableBufferTest, growAtBothEnds) {
    Buffer cb = {2, 3};
    cb.push_front(1);
    EXPECT_EQ(cb.capacity(), 4);
    EXPECT_THAT(cb, testing::ElementsAre(1, 2, 3));

    cb.push_back(4);
    cb.push_back(5);
    EXPECT_EQ(cb.capacity(), 8);
    EXPECT_THAT(cb, testing::ElementsAre(1, 2, 3, 4, 5));
}

TEST(ExtendableBufferTest, resizeKeepsCapacityWhenShrinking) {
    Buffer cb = {1, 2, 3, 4, 5};
    cb.resize(7, 6);
    EXPECT_THAT(cb, testing::ElementsAre(1, 2, 3, 4, 5, 6, 6));

    auto capacity = cb.capacity();
    cb.resize(3);
    EXPECT_EQ(cb.capacity(), capacity);
    EXPECT_THAT(cb, testing::ElementsAre(1, 2, 3));
}

TEST(ExtendableBufferTest, swapWrappedStorage) {
    auto cb = wrappedBuffer(7);
    Buffer other = {8, 9};
    auto* first = &cb.front();

    swap(cb, other);
    EXPECT_EQ(&other.front(), first);
    EXPECT_EQ(other.capacity(), 7);
    EXPECT_EQ(cb.capacity(), 2);
    EXPECT_THAT(other, testing::ElementsAre(3, 1, 0, 2, 4));
    EXPECT_THAT(cb, testing::ElementsAre(8, 9));
}

TEST(ExtendableBufferTest, insertValueWithGrowth) {
    auto cb = wrappedBuffer(5);
    auto inserted = cb.insert(cb.begin() + 2, 10);

    EXPECT_EQ(inserted, cb.begin() + 2);
    EXPECT_EQ(cb.capacity(), 10);
    EXPECT_THAT(cb, testing::ElementsAre(3, 1, 10, 0, 2, 4));
}

TEST(ExtendableBufferTest, insertRepeatedValue) {
    auto cb = wrappedBuffer(7);
    cb.insert(cb.begin() + 2, 2u, 8);

    EXPECT_EQ(cb.capacity(), 7);
    EXPECT_THAT(cb, testing::ElementsAre(3, 1, 8, 8, 0, 2, 4));
}

TEST(ExtendableBufferTest, insertRangeWithoutGrowth) {
    auto cb = wrappedBuffer(8);
    int data[] = {1, 2, 3, 4, 5};
    cb.insert(cb.begin() + 2, data + 1, data + 4);

    EXPECT_EQ(cb.capacity(), 8);
    EXPECT_THAT(cb, testing::ElementsAre(3, 1, 2, 3, 4, 0, 2, 4));
}

TEST(ExtendableBufferTest, insertInitializerListWithGrowth) {
    auto cb = wrappedBuffer(5);
    cb.insert(cb.begin() + 2, {6, 7, 8});

    EXPECT_EQ(cb.capacity(), 10);
    EXPECT_THAT(cb, testing::ElementsAre(3, 1, 6, 7, 8, 0, 2, 4));
}

TEST(ExtendableBufferTest, assignLargerRange) {
    Buffer cb = {1, 2};
    cb.assign({3, 4, 5, 6, 7});

    EXPECT_GE(cb.capacity(), 5);
    EXPECT_THAT(cb, testing::ElementsAre(3, 4, 5, 6, 7));
}

}
