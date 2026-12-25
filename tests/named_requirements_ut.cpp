#include <circular_buffer.hpp>
#include <gtest/gtest.h>

#include <iterator>
#include <type_traits>
#include <utility>

namespace {

using T = circular_buffer<int>;

constexpr bool checkWrappedIterators() {
    int data[] = {2, 3, 1};
    T::iterator first(data, 2, 3);
    T::const_iterator last = first + 3;
    auto it = std::next(first);
    *it = 4;
    T::const_reverse_iterator reverse(last);

    return first < it && last - first == 3 && *first == 1 && *it == 4 &&
           *std::prev(last) == 3 && reverse[1] == 4 && first.operator->() == data + 2;
}

static_assert(checkWrappedIterators());

static_assert(std::is_same_v<T::value_type, int>);
static_assert(std::is_same_v<T::difference_type, std::ptrdiff_t>);
static_assert(std::is_same_v<T::size_type, std::size_t>);

static_assert(std::is_same_v<decltype(std::declval<T&>().begin()), T::iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().end()), T::iterator>);
static_assert(std::is_same_v<decltype(std::declval<const T&>().begin()), T::const_iterator>);
static_assert(std::is_same_v<decltype(std::declval<const T&>().end()), T::const_iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().cbegin()), T::const_iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().cend()), T::const_iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().size()), T::size_type>);
static_assert(std::is_same_v<decltype(std::declval<T&>().max_size()), T::size_type>);
static_assert(std::is_same_v<decltype(std::declval<T&>().empty()), bool>);
static_assert(std::is_same_v<decltype(std::declval<T&>() == std::declval<const T&>()), bool>);
static_assert(std::is_same_v<decltype(std::declval<T&>() != std::declval<const T&>()), bool>);

static_assert(std::is_copy_constructible_v<T>);
static_assert(std::is_swappable_v<T>);
static_assert(std::is_default_constructible_v<T>);
static_assert(std::is_assignable_v<T&, T&>);
static_assert(std::is_assignable_v<T&, const T&>);
static_assert(std::is_assignable_v<T&, const T>);

static_assert(std::is_constructible_v<T, T::allocator_type>);
static_assert(std::is_constructible_v<T, T&&, const T::allocator_type&>);

static_assert(std::is_same_v<decltype(std::declval<T&>().get_allocator()), T::allocator_type>);

static_assert(std::is_constructible_v<T, T::size_type, T::value_type>);
static_assert(std::is_constructible_v<T, std::initializer_list<T::value_type>>);
static_assert(std::is_assignable_v<T&, std::initializer_list<T::value_type>>);

static_assert(std::is_same_v<decltype(std::declval<T&>().front()), T::reference>);
static_assert(std::is_same_v<decltype(std::declval<const T&>().front()), T::const_reference>);
static_assert(std::is_same_v<decltype(std::declval<T&>().back()), T::reference>);
static_assert(std::is_same_v<decltype(std::declval<const T&>().back()), T::const_reference>);

static_assert(std::is_same_v<decltype(std::declval<T&>().push_front(std::declval<int&>())), void>);
static_assert(std::is_same_v<decltype(std::declval<T&>().push_back(std::declval<int&>())), void>);

static_assert(std::is_same_v<decltype(std::declval<T&>().pop_front()), void>);
static_assert(std::is_same_v<decltype(std::declval<T&>().pop_back()), void>);

static_assert(std::is_same_v<decltype(std::declval<T&>().insert(T::const_iterator{}, std::declval<int&>())), T::iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().insert(T::const_iterator{}, 2u, std::declval<int&>())), T::iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().erase(T::const_iterator{})), T::iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().erase(T::const_iterator{}, T::const_iterator{})), T::iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().clear()), void>);

static_assert(std::is_same_v<T::reverse_iterator, std::reverse_iterator<T::iterator>>);
static_assert(std::is_same_v<T::const_reverse_iterator, std::reverse_iterator<T::const_iterator>>);
static_assert(std::is_same_v<decltype(std::declval<T&>().rbegin()), T::reverse_iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().rend()), T::reverse_iterator>);
static_assert(std::is_same_v<decltype(std::declval<const T&>().rbegin()), T::const_reverse_iterator>);
static_assert(std::is_same_v<decltype(std::declval<const T&>().rend()), T::const_reverse_iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().crbegin()), T::const_reverse_iterator>);
static_assert(std::is_same_v<decltype(std::declval<T&>().crend()), T::const_reverse_iterator>);

TEST(NamedRequirements, ReverseIterator) {
    T values(3);
    EXPECT_EQ(values.rbegin(), values.rend());

    values.push_front(1);
    values.push_back(2);
    values.push_back(3);
    const T& view = values;

    EXPECT_EQ(values.rbegin().base(), values.end());
    EXPECT_EQ(view.crend().base(), view.cbegin());
    EXPECT_EQ(view.crend() - values.rbegin(), 3);
    EXPECT_EQ(view.rbegin()[2], 1);

    *(values.rbegin() + 1) = 7;
    EXPECT_EQ(view.crbegin()[1], 7);
    EXPECT_EQ(values[1], 7);
}

}
