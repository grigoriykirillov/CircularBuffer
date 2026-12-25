#include <circular_buffer.hpp>

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <algorithm>
#include <memory>
#include <memory_resource>
#include <sstream>
#include <string>
#include <utility>

namespace {

using Buffer = circular_buffer<int>;
static_assert(std::is_nothrow_move_constructible_v<Buffer>);
static_assert(std::is_nothrow_move_assignable_v<Buffer>);
static_assert(std::is_same_v<std::iterator_traits<Buffer::iterator>::iterator_category,
                             std::random_access_iterator_tag>);
static_assert(std::is_same_v<std::iterator_traits<Buffer::const_reverse_iterator>::iterator_category,
                             std::random_access_iterator_tag>);
static_assert(std::is_convertible_v<Buffer::reverse_iterator, Buffer::const_reverse_iterator>);
static_assert(!std::is_convertible_v<Buffer::const_iterator, Buffer::iterator>);
static_assert(std::is_same_v<decltype(*std::declval<Buffer::const_reverse_iterator>()), const int&>);

struct FinalAllocator final : std::allocator<int> {};

static_assert(sizeof(Buffer) == sizeof(int*) + 3 * sizeof(size_t));
static_assert(std::is_base_of_v<std::allocator<int>, Buffer>);
static_assert(!std::is_base_of_v<FinalAllocator, circular_buffer<int, false, FinalAllocator>>);

TEST(BufferAllocatorTest, finalAllocator) {
    circular_buffer<int, false, FinalAllocator> values(2);
    values.push_back(1);
    values.push_front(2);

    EXPECT_THAT(values, testing::ElementsAre(2, 1));
}

TEST(BufferIteratorTest, sortWrappedRange) {
    Buffer values = {0, 3, 1, 4};
    values.push_back(2);

    EXPECT_LT(values.begin(), values.cend());
    EXPECT_GT(values.crend(), values.rbegin());
    EXPECT_LE(values.cbegin(), values.begin());
    EXPECT_GE(values.rbegin(), values.crbegin());

    std::sort(values.begin(), values.end());
    EXPECT_THAT(values, testing::ElementsAre(1, 2, 3, 4));

    std::sort(values.rbegin(), values.rend());
    EXPECT_THAT(values, testing::ElementsAre(4, 3, 2, 1));
}

TEST(BufferMoveTest, wrappedStorage) {
    Buffer original = {1, 2, 3};
    original.push_back(4);
    int* first = &original.front();
    Buffer moved(std::move(original));
    EXPECT_TRUE(original.empty());
    EXPECT_EQ(&moved.front(), first);

    Buffer target = {7, 8};
    target = std::move(moved);
    EXPECT_TRUE(moved.empty());
    EXPECT_EQ(&target.front(), first);
    EXPECT_THAT(target, testing::ElementsAre(2, 3, 4));
    original = target;
    target.front() = 0;
    EXPECT_EQ(original.front(), 2);
    auto& alias = original;
    original = alias;
    original = std::move(alias);
    EXPECT_THAT(original, testing::ElementsAre(2, 3, 4));
}

TEST(BufferMoveTest, moveOnlyElements) {
    circular_buffer<std::unique_ptr<int>, true> values;
    values.push_back(std::make_unique<int>(2));
    values.push_front(std::make_unique<int>(1));
    values.insert(values.end(), std::make_unique<int>(3));
    values.erase(values.begin() + 1);
    values.resize(6);
    EXPECT_EQ(*values.front(), 1);
    EXPECT_EQ(*values[1], 3);
    EXPECT_EQ(values.back(), nullptr);
}

TEST(BufferMoveTest, unequalAllocators) {
    std::pmr::monotonic_buffer_resource a;
    std::pmr::monotonic_buffer_resource b;
    using Alloc = std::pmr::polymorphic_allocator<int>;
    using PmrBuffer = circular_buffer<int, false, Alloc>;
    PmrBuffer src({1, 2, 3}, Alloc(&a));
    PmrBuffer dst(2, Alloc(&b));
    dst = src;
    EXPECT_EQ(dst.get_allocator().resource(), &b);
    EXPECT_THROW(dst.swap(src), std::invalid_argument);
    dst = std::move(src);
    EXPECT_EQ(dst.get_allocator().resource(), &b);
    EXPECT_TRUE(src.empty());
    EXPECT_THAT(dst, testing::ElementsAre(1, 2, 3));
}

TEST(BufferLifetimeTest, overwriteStrings) {
    circular_buffer<std::string> empty;
    EXPECT_THROW(empty.push_back("a"), std::length_error);
    EXPECT_THROW(empty.push_front("a"), std::length_error);

    circular_buffer<std::string> values(3);
    values.resize(3, std::string(100, 'x'));
    EXPECT_EQ(values.capacity(), 3);
    values.push_back("b");
    values.push_front("a");
    EXPECT_EQ(values.front(), "a");
    EXPECT_EQ(values.back(), std::string(100, 'x'));
    values.insert(values.end(), "c");
    EXPECT_EQ(values.back(), "c");
    values.assign(2, values.back());
    EXPECT_THAT(values, testing::ElementsAre("c", "c"));
}

TEST(BufferLifetimeTest, singlePassAndAliasing) {
    std::istringstream input("1 2 3");
    circular_buffer<int, true> values;
    values.assign(std::istream_iterator<int>(input), std::istream_iterator<int>());
    values.insert(values.begin() + 1, values.begin(), values.end());
    EXPECT_THAT(values, testing::ElementsAre(1, 1, 2, 3, 2, 3));
    values.assign(values.rbegin(), values.rend());
    EXPECT_THAT(values, testing::ElementsAre(3, 2, 3, 2, 1, 1));
    EXPECT_EQ(values.begin() - values.cend(), -6);
}

TEST(BufferLifetimeTest, appendWithoutReallocation) {
    Buffer values(6);
    values.push_front(1);
    auto* first = &values.front();
    auto inserted = values.insert(values.end(), 2, values.front());
    EXPECT_EQ(inserted, values.begin() + 1);
    values.resize(5, 2);
    values.resize(6);
    EXPECT_EQ(first, &values.front());
    EXPECT_THAT(values, testing::ElementsAre(1, 1, 1, 2, 2, 0));
}

TEST(BufferLifetimeTest, rangeConstructionAndInsertion) {
    std::istringstream input("1 2 3");
    using Iter = std::istream_iterator<int>;
    Buffer fixed(Iter{input}, Iter{});
    EXPECT_EQ(fixed.capacity(), 3);
    EXPECT_THAT(fixed, testing::ElementsAre(1, 2, 3));
    Buffer copy(fixed.begin(), fixed.end());
    EXPECT_EQ(fixed, copy);
    std::istringstream more("5 6");
    copy.insert(copy.begin() + 1, Iter{more}, Iter{});
    EXPECT_THAT(copy, testing::ElementsAre(1, 5, 6));
}

struct MoveOnly {
    static inline int alive = 0;
    int value;

    explicit MoveOnly(int n) : value(n) {
        ++alive;
    }

    MoveOnly(MoveOnly&& other) : value(std::exchange(other.value, -1)) {
        if (value == 2) {
            throw std::runtime_error("Move failed");
        }

        ++alive;
    }

    ~MoveOnly() {
        --alive;
    }
};

TEST(BufferLifetimeTest, throwingMoveOnly) {
    {
        circular_buffer<MoveOnly, true> values(2);
        values.push_back(MoveOnly(1));
        values.push_back(MoveOnly(3));
        values.back().value = 2;
        EXPECT_THROW(values.reserve(8), std::runtime_error);
        EXPECT_EQ(values.size(), 2);
        EXPECT_EQ(values.capacity(), 2);
        EXPECT_EQ(MoveOnly::alive, 2);
        values.clear();
        values.push_front(MoveOnly(4));
        EXPECT_EQ(values.front().value, 4);
    }

    EXPECT_EQ(MoveOnly::alive, 0);
}

struct ThrowingValue {
    static inline int alive = 0;
    static inline int copies_left = -1;
    int value;

    explicit ThrowingValue(int n) : value(n) {
        ++alive;
    }

    ThrowingValue(const ThrowingValue& other) : value(other.value) {
        if (copies_left == 0) {
            throw std::runtime_error("Copy failed");
        }

        if (copies_left > 0) {
            --copies_left;
        }

        ++alive;
    }

    ThrowingValue& operator=(const ThrowingValue&) = delete;

    ~ThrowingValue() {
        --alive;
    }
};

TEST(BufferLifetimeTest, overwriteWithoutAssignment) {
    circular_buffer<ThrowingValue> values(2);
    values.push_back(ThrowingValue(1));
    values.push_back(ThrowingValue(2));
    ThrowingValue::copies_left = 0;
    EXPECT_THROW(values.push_front(values.back()), std::runtime_error);
    ThrowingValue::copies_left = -1;
    EXPECT_EQ(values.front().value, 1);
    EXPECT_EQ(values.back().value, 2);
    values.push_back(values.front());
    EXPECT_EQ(values.front().value, 2);
    EXPECT_EQ(values.back().value, 1);
    EXPECT_EQ(ThrowingValue::alive, 2);
}

TEST(BufferLifetimeTest, rollback) {
    using Values = circular_buffer<ThrowingValue, true>;
    {
        Values values(3);
        values.push_back(ThrowingValue(2));
        values.push_front(ThrowingValue(1));
        values.push_back(ThrowingValue(3));
        Values other(1, ThrowingValue(9));
        auto check = [&] {
            EXPECT_EQ(ThrowingValue::alive, 4);
            ASSERT_EQ(values.size(), 3);
            EXPECT_EQ(values.capacity(), 3);
            EXPECT_EQ(values[0].value, 1);
            EXPECT_EQ(values[1].value, 2);
            EXPECT_EQ(values[2].value, 3);
            EXPECT_EQ(other.front().value, 9);
        };

        ThrowingValue::copies_left = 1;
        EXPECT_THROW(Values(4, values.front()), std::runtime_error);
        check();
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(other = values, std::runtime_error);
        check();
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(values.reserve(10), std::runtime_error);
        check();
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(values.push_front(values.back()), std::runtime_error);
        check();
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(values.insert(values.begin() + 1, values.front()), std::runtime_error);
        check();
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(values.assign(3, values.back()), std::runtime_error);
        check();
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(values.erase(values.begin() + 1), std::runtime_error);
        check();
        ThrowingValue::copies_left = -1;
        values.reserve(8);
        ThrowingValue::copies_left = 1;
        EXPECT_THROW(values.resize(7, values.back()), std::runtime_error);
        EXPECT_EQ(values.size(), 3);
        EXPECT_EQ(values.front().value, 1);
        EXPECT_NO_THROW(values.pop_front());
        EXPECT_EQ(values.size(), 2);
        EXPECT_EQ(values.capacity(), 8);
        EXPECT_EQ(values.front().value, 2);
        ThrowingValue::copies_left = -1;
    }

    EXPECT_EQ(ThrowingValue::alive, 0);
}

struct Immovable {
    int value;

    Immovable(int a, int b) : value(a + b) {
        if (a < 0) {
            throw std::runtime_error("Construction failed");
        }
    }

    Immovable(const Immovable&) = delete;
    Immovable& operator=(const Immovable&) = delete;
};

TEST(BufferEmplaceTest, fixedImmovable) {
    circular_buffer<Immovable> values(2);
    auto& last = values.emplace_back(3, 4);
    auto& first = values.emplace_front(1, 2);
    EXPECT_EQ(&last, &values.back());
    EXPECT_EQ(&first, &values.front());

    EXPECT_THROW(values.emplace_front(-1, 0), std::runtime_error);
    EXPECT_EQ(values.front().value, 3);
    EXPECT_EQ(values.back().value, 7);

    EXPECT_EQ(values.emplace_back(4, 5).value, 9);
    EXPECT_EQ(values.front().value, 7);
    EXPECT_EQ(values.emplace_front(5, 6).value, 11);
    EXPECT_EQ(values.back().value, 7);
}

TEST(BufferEmplaceTest, growthAndAliasing) {
    circular_buffer<std::string, true> values;
    values.emplace_back(4, 'x');
    auto& first = values.emplace_front(values.back(), 1, 2);
    EXPECT_EQ(&first, &values.front());
    EXPECT_EQ(first, "xx");

    auto& last = values.emplace_back(values.front());
    EXPECT_EQ(&last, &values.back());
    EXPECT_EQ(values.capacity(), 4);
    EXPECT_THAT(values, testing::ElementsAre("xx", "xxxx", "xx"));
}

TEST(BufferEmplaceTest, defaultAndMoveOnly) {
    Buffer values(1);
    EXPECT_EQ(values.emplace_back(), 0);
    values.emplace_front(7) = 8;
    EXPECT_EQ(values.back(), 8);
    EXPECT_EQ(values.emplace_back(), 0);

    circular_buffer<std::unique_ptr<int>, true> pointers;
    auto ptr = std::make_unique<int>(5);
    EXPECT_EQ(*pointers.emplace_front(std::move(ptr)), 5);
    EXPECT_FALSE(ptr);
    EXPECT_EQ(pointers.emplace_back(), nullptr);
}

TEST(BufferEmplaceTest, positionAndGrowth) {
    circular_buffer<std::string, true> values(2);
    auto last = values.emplace(values.cend(), 3, 'b');
    EXPECT_EQ(last, values.begin());
    auto first = values.emplace(values.cbegin(), 2, 'a');
    EXPECT_EQ(first, values.begin());

    auto middle = values.emplace(values.cbegin() + 1, values.back(), 1, 2);
    EXPECT_EQ(middle, values.begin() + 1);
    EXPECT_EQ(values.capacity(), 4);
    EXPECT_THAT(values, testing::ElementsAre("aa", "bb", "bbb"));

    EXPECT_THROW(values.emplace(middle, values.front(), 10, 1), std::out_of_range);
    EXPECT_THAT(values, testing::ElementsAre("aa", "bb", "bbb"));
}

TEST(BufferEmplaceTest, fixedOverflow) {
    Buffer values = {1, 2, 3};
    auto last = values.emplace(values.end(), 4);
    EXPECT_EQ(last, values.end() - 1);
    EXPECT_THAT(values, testing::ElementsAre(2, 3, 4));

    auto first = values.emplace(values.begin(), 1);
    EXPECT_EQ(first, values.begin());
    EXPECT_THAT(values, testing::ElementsAre(1, 2, 3));

    auto middle = values.emplace(values.begin() + 1, 5);
    EXPECT_EQ(middle, values.begin() + 1);
    EXPECT_THAT(values, testing::ElementsAre(1, 5, 2));
}

template <typename T, typename = void>
struct HasReserve : std::false_type {};

template <typename T>
struct HasReserve<T, std::void_t<decltype(std::declval<T&>().reserve(1))>> : std::true_type {};

template <typename T, typename = void>
struct HasShrinkToFit : std::false_type {};

template <typename T>
struct HasShrinkToFit<T, std::void_t<decltype(std::declval<T&>().shrink_to_fit())>> : std::true_type {};

static_assert(!HasReserve<Buffer>::value);
static_assert(!HasShrinkToFit<Buffer>::value);
static_assert(HasReserve<circular_buffer<int, true>>::value);
static_assert(HasShrinkToFit<circular_buffer<int, true>>::value);

TEST(BufferCapacityTest, fixedResize) {
    Buffer values(3);
    values.resize(3, 5);
    values.resize(1);
    values.resize(2);
    EXPECT_THROW(values.resize(4), std::length_error);
    EXPECT_THROW(values.resize(4, 7), std::length_error);
    EXPECT_EQ(values.capacity(), 3);
    EXPECT_THAT(values, testing::ElementsAre(5, 0));
}

TEST(BufferCapacityTest, resizeAndShrink) {
    circular_buffer<int, true> values(8);
    values.emplace_front(2);
    values.emplace_front(1);
    values.emplace_back(3);
    values.emplace_back(4);
    values.pop_front();
    values.pop_back();
    EXPECT_EQ(values.capacity(), 8);

    values.shrink_to_fit();
    EXPECT_EQ(values.capacity(), 2);
    EXPECT_THAT(values, testing::ElementsAre(2, 3));
    auto first = &values.front();
    values.shrink_to_fit();
    EXPECT_EQ(first, &values.front());

    values.resize(4, values.front());
    values.resize(5);
    EXPECT_THAT(values, testing::ElementsAre(2, 3, 2, 2, 0));
    values.clear();
    values.shrink_to_fit();
    EXPECT_EQ(values.capacity(), 0);
    EXPECT_EQ(values.emplace_back(7), 7);
}

TEST(BufferCapacityTest, shrinkMoveOnly) {
    circular_buffer<std::unique_ptr<int>, true> values(4);
    values.emplace_back(std::make_unique<int>(1));
    values.emplace_back(std::make_unique<int>(3));
    auto middle = values.emplace(values.begin() + 1, std::make_unique<int>(2));
    EXPECT_EQ(**middle, 2);

    values.shrink_to_fit();
    EXPECT_EQ(values.capacity(), 3);
    EXPECT_EQ(*values.front(), 1);
    EXPECT_EQ(*values[1], 2);
    EXPECT_EQ(*values.back(), 3);
    values.reserve(4);
    EXPECT_EQ(values.capacity(), 4);
    EXPECT_EQ(*values.back(), 3);
}

TEST(BufferCapacityTest, shrinkRollback) {
    circular_buffer<ThrowingValue, true> values(5);
    values.emplace_front(1);
    values.emplace_back(2);
    ThrowingValue::copies_left = 1;
    EXPECT_THROW(values.shrink_to_fit(), std::runtime_error);
    ThrowingValue::copies_left = -1;

    EXPECT_EQ(ThrowingValue::alive, 2);
    EXPECT_EQ(values.capacity(), 5);
    EXPECT_EQ(values.front().value, 1);
    EXPECT_EQ(values.back().value, 2);
}

}
