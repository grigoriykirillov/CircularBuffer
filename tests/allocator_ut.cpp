#include <circular_buffer.hpp>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <memory>

class NodeTag {};

class SomeObj {
public:
    static inline int ConstructorCalled = 0;
    static inline int DestructorCalled = 0;

    SomeObj() {
        ++ConstructorCalled;
    }

    ~SomeObj() {
        ++DestructorCalled;
    }
};

template<typename T>
class TestAllocator {
public:
    using value_type = T;
    using pointer = T*;
    using size_type = size_t;
    using is_always_equal = std::true_type;

    static inline int AllocationCount = 0;
    static inline int ElementsAllocated = 0;

    TestAllocator() = default;

    template<typename U>
    TestAllocator(const TestAllocator<U>&) {
    }

    pointer allocate(size_type sz) {
        if constexpr (std::is_same_v<T, SomeObj>) {
            ++TestAllocator<SomeObj>::AllocationCount;
            TestAllocator<SomeObj>::ElementsAllocated += sz;
        } else {
            ++TestAllocator<NodeTag>::AllocationCount;
            TestAllocator<NodeTag>::ElementsAllocated += sz;
        }

        return std::allocator<T>{}.allocate(sz);
    }

    void deallocate(pointer p, std::size_t sz) {
        std::allocator<T>{}.deallocate(p, sz);
    }

    bool operator==(const TestAllocator&) const {
        return true;
    }

    bool operator!=(const TestAllocator& other) const {
        return !(*this == other);
    }
};

using Alloc = TestAllocator<SomeObj>;
static_assert(std::is_copy_constructible_v<Alloc>);
static_assert(std::is_same_v<decltype(*std::declval<Alloc&>().allocate(1)), SomeObj&>);
static_assert(std::is_same_v<decltype(std::declval<Alloc&>().deallocate(nullptr, 1)), void>);
static_assert(std::is_same_v<decltype(Alloc{} == Alloc{}), bool>);
static_assert(std::is_same_v<decltype(Alloc{} != Alloc{}), bool>);

class WorkWithAllocatorTest : public testing::Test {
public:
    void SetUp() override {
        SomeObj::ConstructorCalled = 0;
        SomeObj::DestructorCalled = 0;

        TestAllocator<SomeObj>::AllocationCount = 0;
        TestAllocator<SomeObj>::ElementsAllocated = 0;

        TestAllocator<NodeTag>::AllocationCount = 0;
        TestAllocator<NodeTag>::ElementsAllocated = 0;
    }
};

TEST_F(WorkWithAllocatorTest, fixedStorageLifetime) {
    TestAllocator<SomeObj> allocator;
    circular_buffer<SomeObj, false, TestAllocator<SomeObj>> buffer(5, allocator);

    ASSERT_EQ(TestAllocator<SomeObj>::AllocationCount, 1);
    ASSERT_EQ(TestAllocator<SomeObj>::ElementsAllocated, 5);

    ASSERT_EQ(SomeObj::ConstructorCalled, 0);
    ASSERT_EQ(SomeObj::DestructorCalled, 0);

    for (int i = 0; i < 5; ++i) {
        buffer.push_back(SomeObj{});
    }

    ASSERT_EQ(TestAllocator<SomeObj>::AllocationCount, 1);
    ASSERT_EQ(TestAllocator<SomeObj>::ElementsAllocated, 5);

    ASSERT_EQ(SomeObj::ConstructorCalled, 5);
    ASSERT_EQ(SomeObj::DestructorCalled, 5);
}

#ifdef RUN_EXT_TESTS
TEST_F(WorkWithAllocatorTest, extendedPushBack) {
    TestAllocator<SomeObj> allocator;
    circular_buffer<SomeObj, true, TestAllocator<SomeObj>> buffer(5, allocator);

    for (int i = 0; i < 6; ++i) {
        buffer.push_back(SomeObj{});
    }

    ASSERT_EQ(TestAllocator<SomeObj>::AllocationCount, 2);
    ASSERT_EQ(TestAllocator<SomeObj>::ElementsAllocated, 15);

    ASSERT_EQ(SomeObj::ConstructorCalled, 6);
    ASSERT_EQ(SomeObj::DestructorCalled, 11);
}
#endif

TEST_F(WorkWithAllocatorTest, insertIntoWrappedBuffer) {
    circular_buffer<int, false, TestAllocator<int>> buffer(6);
    buffer.push_front(1);
    buffer.push_back(4);
    buffer.push_back(5);

    auto inserted = buffer.insert(buffer.begin() + 1, {2, 3});
    EXPECT_EQ(*inserted, 2);
    EXPECT_THAT(buffer, testing::ElementsAre(1, 2, 3, 4, 5));

    buffer.insert(buffer.begin() + 2, buffer.back());
    EXPECT_THAT(buffer, testing::ElementsAre(1, 2, 5, 3, 4, 5));
    buffer.assign(0, buffer.front());
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.capacity(), 6);
    EXPECT_EQ(TestAllocator<NodeTag>::AllocationCount, 1);
}

TEST_F(WorkWithAllocatorTest, knownRangeSize) {
    int data[] = {1, 2, 3, 4, 5};
    circular_buffer<int, true, TestAllocator<int>> buffer(std::begin(data), std::end(data));
    EXPECT_THAT(buffer, testing::ElementsAre(1, 2, 3, 4, 5));
    EXPECT_EQ(TestAllocator<NodeTag>::AllocationCount, 1);
}

TEST_F(WorkWithAllocatorTest, popPreservesStorage) {
    circular_buffer<int, true, TestAllocator<int>> buffer(64, 1);

    while (!buffer.empty()) {
        buffer.pop_front();
        buffer.pop_back();
    }

    EXPECT_EQ(buffer.capacity(), 64);
    EXPECT_EQ(TestAllocator<NodeTag>::AllocationCount, 1);
}

TEST_F(WorkWithAllocatorTest, reuseFixedStorage) {
    circular_buffer<int, false, TestAllocator<int>> buffer(6);
    buffer.push_front(2);
    buffer.push_front(1);
    buffer.push_back(3);
    buffer.push_back(4);
    buffer.push_back(5);
    buffer.push_back(6);

    auto inserted = buffer.emplace(buffer.begin() + 1, buffer.back());
    EXPECT_EQ(*inserted, 6);
    EXPECT_THAT(buffer, testing::ElementsAre(1, 6, 2, 3, 4, 5));

    auto next = buffer.erase(buffer.begin() + 1, buffer.begin() + 3);
    EXPECT_EQ(*next, 3);
    EXPECT_THAT(buffer, testing::ElementsAre(1, 3, 4, 5));

    buffer.assign(2, buffer.back());
    EXPECT_THAT(buffer, testing::ElementsAre(5, 5));
    buffer.assign(5, buffer.front());
    EXPECT_THAT(buffer, testing::ElementsAre(5, 5, 5, 5, 5));
    EXPECT_EQ(TestAllocator<NodeTag>::AllocationCount, 1);
}
