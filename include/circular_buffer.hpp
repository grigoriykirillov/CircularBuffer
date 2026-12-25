#pragma once

#if (defined(_MSVC_LANG) && _MSVC_LANG < 201703L) || (!defined(_MSVC_LANG) && __cplusplus < 201703L)
#error "Circular Buffer requires C++17 or newer"
#endif

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace buffer_detail {

template <typename Allocator, bool Empty = std::is_empty_v<Allocator> && !std::is_final_v<Allocator>>
class allocator_storage {
protected:
    explicit constexpr allocator_storage(const Allocator& alloc) : alloc_(alloc) {}
    explicit constexpr allocator_storage(Allocator&& alloc) : alloc_(std::move(alloc)) {}

    constexpr Allocator& allocator_ref() noexcept {
        return alloc_;
    }

    constexpr const Allocator& allocator_ref() const noexcept {
        return alloc_;
    }

private:
    Allocator alloc_;
};

template <typename Allocator>
class allocator_storage<Allocator, true> : private Allocator {
protected:
    explicit constexpr allocator_storage(const Allocator& alloc) : Allocator(alloc) {}
    explicit constexpr allocator_storage(Allocator&& alloc) : Allocator(std::move(alloc)) {}

    constexpr Allocator& allocator_ref() noexcept {
        return *this;
    }

    constexpr const Allocator& allocator_ref() const noexcept {
        return *this;
    }
};

template <typename Iter, typename Tag>
using has_category = std::is_base_of<Tag, typename std::iterator_traits<Iter>::iterator_category>;

template <typename Iter>
using enable_input = std::enable_if_t<has_category<Iter, std::input_iterator_tag>::value, bool>;

} // namespace buffer_detail

template<typename T, bool Extendable = false, typename Allocator = std::allocator<T>>
class circular_buffer : private buffer_detail::allocator_storage<Allocator> {
private:
    using AllocatorBase = buffer_detail::allocator_storage<Allocator>;
    using AllocatorBase::allocator_ref;

    static constexpr size_t kSpare = !Extendable && !std::is_nothrow_move_assignable_v<T>;
    static constexpr bool kSafeRotate = std::is_nothrow_move_constructible_v<T> &&
        std::is_nothrow_move_assignable_v<T> && std::is_nothrow_swappable_v<T>;

    T* data_ = nullptr;
    size_t capacity_ = 0;
    size_t size_ = 0;
    size_t head_ = 0;

    template <bool IsConst>
    class base_iterator {
    public:
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using reference = std::conditional_t<IsConst, const T&, T&>;
        using pointer = std::conditional_t<IsConst, const T*, T*>;
        using iterator_category = std::random_access_iterator_tag;

        friend class circular_buffer;

        constexpr base_iterator() noexcept = default;
        constexpr base_iterator(T* pointer, size_t offset, size_t cap, size_t pos = 0) noexcept
            : data_(pointer)
            , head_offset_(offset)
            , cap_(cap)
            , cur_pos_(pos)
        {}

        template <bool OtherConst, std::enable_if_t<IsConst && !OtherConst, bool> = true>
        constexpr base_iterator(const base_iterator<OtherConst>& other) noexcept
            : base_iterator(other.data_, other.head_offset_, other.cap_, other.cur_pos_)
        {}

        constexpr base_iterator(const base_iterator& other) noexcept = default;
        constexpr base_iterator& operator=(const base_iterator& other) noexcept = default;

        constexpr reference operator*() const noexcept {
            return data_[get_index()];
        }

        constexpr pointer operator->() const noexcept {
            return std::addressof(data_[get_index()]);
        }

        constexpr base_iterator& operator++() noexcept {
            ++cur_pos_;
            return *this;
        }

        constexpr base_iterator operator++(int) noexcept {
            base_iterator copy = *this;
            ++cur_pos_;

            return copy;
        }

        constexpr base_iterator& operator+=(difference_type n) noexcept {
            cur_pos_ += n;
            return *this;
        }

        friend constexpr base_iterator operator+(const base_iterator& it, difference_type n) noexcept {
            base_iterator tmp = it;
            return tmp += n;
        }

        friend constexpr base_iterator operator+(difference_type n, const base_iterator& it) noexcept {
            return it + n;
        }

        constexpr base_iterator& operator--() noexcept {
            --cur_pos_;
            return *this;
        }

        constexpr base_iterator operator--(int) noexcept {
            base_iterator copy = *this;
            --cur_pos_;

            return copy;
        }

        constexpr base_iterator& operator-=(difference_type n) noexcept {
            cur_pos_ -= n;
            return *this;
        }

        constexpr base_iterator operator-(difference_type n) const noexcept {
            base_iterator tmp = *this;
            return tmp -= n;
        }

        template <bool ConstQuality>
        constexpr difference_type operator-(const base_iterator<ConstQuality>& other) const noexcept {
            return static_cast<difference_type>(cur_pos_) - static_cast<difference_type>(other.cur_pos_);
        }

        constexpr reference operator[](difference_type n) const noexcept {
            return *(*this + n);
        }

        template <bool ConstQuality>
        constexpr bool operator<(const base_iterator<ConstQuality>& other) const noexcept {
            return cur_pos_ < other.cur_pos_;
        }

        template <bool ConstQuality>
        constexpr bool operator>(const base_iterator<ConstQuality>& other) const noexcept {
            return other < *this;
        }

        template <bool ConstQuality>
        constexpr bool operator<=(const base_iterator<ConstQuality>& other) const noexcept {
            return !(other < *this);
        }

        template <bool ConstQuality>
        constexpr bool operator>=(const base_iterator<ConstQuality>& other) const noexcept {
            return !(*this < other);
        }

        template <bool ConstQuality>
        constexpr bool operator==(const base_iterator<ConstQuality>& other) const noexcept {
            return (data_ == other.data_) && (cur_pos_ == other.cur_pos_);
        }

        template <bool ConstQuality>
        constexpr bool operator!=(const base_iterator<ConstQuality>& other) const noexcept {
            return !(*this == other);
        }

    private:
        T* data_ = nullptr;
        size_t head_offset_ = 0;
        size_t cap_ = 0;
        size_t cur_pos_ = 0;

        template <bool ConstQuality>
        friend class base_iterator;

        constexpr size_t get_index() const noexcept {
            size_t index = head_offset_ + cur_pos_;
            return index < cap_ ? index : index - cap_;
        }
    };

public:
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;

    using size_type = size_t;
    using difference_type = std::ptrdiff_t;

    using allocator_type = Allocator;
    using alloc_traits = std::allocator_traits<Allocator>;

    using iterator = base_iterator<false>;
    using const_iterator = base_iterator<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    circular_buffer() noexcept(noexcept(Allocator())) : circular_buffer(Allocator()) {}

    explicit circular_buffer(const Allocator& alloc) noexcept : circular_buffer(0, alloc) {}

    explicit circular_buffer(size_t cap, const Allocator& alloc = Allocator())
        : AllocatorBase(alloc)
        , capacity_(cap)
    {
        if (capacity_ > max_size()) {
            throw std::length_error("Capacity exceeds max_size");
        }

        if (capacity_ > 0) {
            data_ = alloc_traits::allocate(allocator_ref(), storage_size());
        }
    }

    explicit circular_buffer(size_t cap, const T& value, const Allocator& alloc = Allocator())
        : circular_buffer(cap, alloc)
    {
        while (size_ < capacity_) {
            append(value);
        }
    }

    template <typename InputIter, buffer_detail::enable_input<InputIter> = true>
    circular_buffer(InputIter first, InputIter last, const Allocator& alloc = Allocator())
        : circular_buffer(alloc)
    {
        if constexpr (!Extendable && !buffer_detail::has_category<InputIter, std::forward_iterator_tag>::value) {
            circular_buffer<T, true, Allocator> values(std::move(first), last, allocator_ref());
            reallocate(values.size());

            for (auto& value : values) {
                append(std::move_if_noexcept(value));
            }
        } else {
            size_t cap = 0;

            if constexpr (buffer_detail::has_category<InputIter, std::forward_iterator_tag>::value) {
                cap = std::distance(first, last);
            }

            circular_buffer tmp(std::move(first), std::move(last), cap, allocator_ref());
            swap_data(tmp);
        }
    }

    template <typename InputIter, buffer_detail::enable_input<InputIter> = true>
    circular_buffer(InputIter first, InputIter last, size_t cap, const Allocator& alloc = Allocator())
        : circular_buffer(cap, alloc)
    {
        for (; first != last; ++first) {
            if (size_ == capacity_) {
                reallocate(capacity_for(size_ + 1));
            }

            append(*first);
        }
    }

    circular_buffer(std::initializer_list<T> list, const Allocator& alloc = Allocator())
        : circular_buffer(list.begin(), list.end(), list.size(), alloc)
    {}

    circular_buffer(const circular_buffer& other)
        : circular_buffer(other, alloc_traits::select_on_container_copy_construction(other.allocator_ref()))
    {}

    circular_buffer(const circular_buffer& other, const Allocator& alloc)
        : circular_buffer(other.begin(), other.end(), other.capacity_, alloc)
    {}

    circular_buffer(circular_buffer&& other) noexcept
        : AllocatorBase(std::move(other.allocator_ref()))
    {
        swap_data(other);
    }

    circular_buffer(circular_buffer&& other, const Allocator& alloc)
        : circular_buffer(alloc)
    {
        if (allocator_ref() == other.allocator_ref()) {
            swap_data(other);
        } else {
            reallocate(other.capacity_);
            transfer(other, 0, other.size_);
            other.clear();
        }
    }

    circular_buffer& operator=(const circular_buffer& other) {
        if (this == &other) {
            return *this;
        }

        if constexpr (alloc_traits::propagate_on_container_copy_assignment::value) {
            circular_buffer tmp(other, other.allocator_ref());
            circular_buffer old(allocator_ref());
            old.swap_data(*this);
            allocator_ref() = other.allocator_ref();
            swap_data(tmp);
        } else {
            circular_buffer tmp(other, allocator_ref());
            swap_data(tmp);
        }

        return *this;
    }

    circular_buffer& operator=(circular_buffer&& other) noexcept(
        alloc_traits::propagate_on_container_move_assignment::value || alloc_traits::is_always_equal::value) {
        if (this == &other) {
            return *this;
        }

        if constexpr (alloc_traits::propagate_on_container_move_assignment::value) {
            circular_buffer old(allocator_ref());
            old.swap_data(*this);
            allocator_ref() = std::move(other.allocator_ref());
            swap_data(other);
        } else {
            circular_buffer tmp(std::move(other), allocator_ref());
            swap_data(tmp);
        }

        return *this;
    }

    circular_buffer& operator=(std::initializer_list<T> list) {
        circular_buffer tmp(list, allocator_ref());
        swap_data(tmp);

        return *this;
    }

    ~circular_buffer() {
        clear();

        if (data_) {
            alloc_traits::deallocate(allocator_ref(), data_, storage_size());
        }
    }

    void swap(circular_buffer& other) noexcept(
        alloc_traits::propagate_on_container_swap::value || alloc_traits::is_always_equal::value) {
        if constexpr (alloc_traits::propagate_on_container_swap::value) {
            using std::swap;
            swap(allocator_ref(), other.allocator_ref());
        } else if constexpr (!alloc_traits::is_always_equal::value) {
            if (!(allocator_ref() == other.allocator_ref())) {
                throw std::invalid_argument("Cannot swap buffers with unequal allocators");
            }
        }

        swap_data(other);
    }

    constexpr size_type capacity() const noexcept {
        return capacity_;
    }

    constexpr size_type size() const noexcept {
        return size_;
    }

    size_type max_size() const noexcept {
        size_t limit = std::min<size_type>(alloc_traits::max_size(allocator_ref()), std::numeric_limits<difference_type>::max());
        return limit > kSpare ? limit - kSpare : 0;
    }

    constexpr allocator_type get_allocator() const noexcept {
        return allocator_ref();
    }

    constexpr bool empty() const noexcept {
        return size_ == 0;
    }

    bool operator==(const circular_buffer& other) const {
        return std::equal(begin(), end(), other.begin(), other.end());
    }

    bool operator!=(const circular_buffer& other) const {
        return !(*this == other);
    }

    bool operator<(const circular_buffer& other) const {
        return std::lexicographical_compare(begin(), end(), other.begin(), other.end());
    }

    bool operator>(const circular_buffer& other) const {
        return other < *this;
    }

    bool operator<=(const circular_buffer& other) const {
        return !(other < *this);
    }

    bool operator>=(const circular_buffer& other) const {
        return !(*this < other);
    }

    constexpr iterator begin() noexcept {
        return iterator{data_, head_, storage_size(), 0};
    }

    constexpr iterator end() noexcept {
        return iterator{data_, head_, storage_size(), size_};
    }

    constexpr const_iterator begin() const noexcept {
        return const_iterator{data_, head_, storage_size(), 0};
    }

    constexpr const_iterator end() const noexcept {
        return const_iterator{data_, head_, storage_size(), size_};
    }

    constexpr const_iterator cbegin() const noexcept {
        return begin();
    }

    constexpr const_iterator cend() const noexcept {
        return end();
    }

    constexpr reverse_iterator rbegin() noexcept {
        return reverse_iterator{end()};
    }

    constexpr reverse_iterator rend() noexcept {
        return reverse_iterator{begin()};
    }

    constexpr const_reverse_iterator rbegin() const noexcept {
        return const_reverse_iterator{cend()};
    }

    constexpr const_reverse_iterator rend() const noexcept {
        return const_reverse_iterator{cbegin()};
    }

    constexpr const_reverse_iterator crbegin() const noexcept {
        return rbegin();
    }

    constexpr const_reverse_iterator crend() const noexcept {
        return rend();
    }

    template <bool Enabled = true, std::enable_if_t<Extendable && Enabled, bool> = true>
    constexpr void reserve(size_t new_cap) {
        if (new_cap > capacity_) {
            reallocate(new_cap);
        }
    }

    template <bool Enabled = true, std::enable_if_t<Extendable && Enabled, bool> = true>
    constexpr void shrink_to_fit() {
        if (size_ < capacity_) {
            reallocate(size_);
        }
    }

    constexpr iterator erase(const_iterator it) {
        check_position(it);

        return erase(it, it == end() ? it : std::next(it));
    }

    constexpr iterator erase(const_iterator first, const_iterator last) {
        check_position(first);
        check_position(last);

        if (first > last) {
            throw std::out_of_range("Invalid erase range");
        }

        size_t pos = first.cur_pos_;
        size_t count = last.cur_pos_ - pos;

        if (count == 0) {
            return begin() + pos;
        }

        if (last == end()) {
            truncate(pos);
        } else if (pos == 0 || (std::is_nothrow_move_assignable_v<T> && pos < size_ - last.cur_pos_)) {
            if constexpr (std::is_nothrow_move_assignable_v<T>) {
                std::move_backward(begin(), begin() + pos, begin() + last.cur_pos_);
            }

            for (size_t i = 0; i < count; ++i) {
                pop_front();
            }
        } else if constexpr (std::is_nothrow_move_assignable_v<T>) {
            std::move(begin() + last.cur_pos_, end(), begin() + pos);
            truncate(size_ - count);
        } else {
            circular_buffer tmp(capacity_, allocator_ref());
            tmp.transfer(*this, 0, pos);
            tmp.transfer(*this, last.cur_pos_, size_);
            swap_data(tmp);
        }

        return begin() + pos;
    }

    constexpr void clear() noexcept {
        truncate(0);
        head_ = 0;
    }

    void assign(size_type n, const value_type& value) {
        if (n == 0) {
            clear();
            return;
        }

        if constexpr (std::is_nothrow_copy_assignable_v<T>) {
            if (n <= capacity_) {
                size_t existing = std::min(n, size_);

                if (n > size_) {
                    resize(n, value);
                }

                std::fill_n(begin(), existing, value);
                truncate(n);
                return;
            }
        }

        circular_buffer tmp(capacity_for(n), allocator_ref());

        while (tmp.size_ < n) {
            tmp.append(value);
        }

        swap_data(tmp);
    }

    template <typename InputIter, buffer_detail::enable_input<InputIter> = true>
    void assign(InputIter first, InputIter last) {
        if (first == last) {
            clear();
            return;
        }

        size_t cap = capacity_;

        if constexpr (buffer_detail::has_category<InputIter, std::forward_iterator_tag>::value) {
            cap = capacity_for(std::distance(first, last));
        }

        circular_buffer tmp(std::move(first), std::move(last), cap, allocator_ref());
        swap_data(tmp);
    }

    void assign(std::initializer_list<T> list) {
        assign(list.begin(), list.end());
    }

    constexpr reference front() noexcept {
        return *begin();
    }

    constexpr const_reference front() const noexcept {
        return *cbegin();
    }

    constexpr reference back() noexcept {
        return *std::prev(end());
    }

    constexpr const_reference back() const noexcept {
        return *std::prev(cend());
    }

    constexpr reference operator[](size_type n) noexcept {
        return *(begin() + n);
    }

    constexpr const_reference operator[](size_type n) const noexcept {
        return *(cbegin() + n);
    }

    constexpr reference at(size_type n) {
        if (n >= size_) {
            throw std::out_of_range("Position is out of range");
        }

        return *(begin() + n);
    }

    constexpr const_reference at(size_type n) const {
        if (n >= size_) {
            throw std::out_of_range("Position is out of range");
        }

        return *(cbegin() + n);
    }

    template <typename... Args>
    reference emplace_back(Args&&... args) {
        return emplace_end(false, std::forward<Args>(args)...);
    }

    template <typename... Args>
    reference emplace_front(Args&&... args) {
        return emplace_end(true, std::forward<Args>(args)...);
    }

    void push_back(const value_type& value) {
        emplace_back(value);
    }

    void push_back(value_type&& value) {
        emplace_back(std::move(value));
    }

    void push_front(const value_type& value) {
        emplace_front(value);
    }

    void push_front(value_type&& value) {
        emplace_front(std::move(value));
    }

    void pop_back() {
        if (empty()) {
            throw std::logic_error("Pop from empty circular_buffer");
        }

        truncate(size_ - 1);
    }

    void pop_front() {
        if (empty()) {
            throw std::logic_error("Pop from empty circular_buffer");
        }

        alloc_traits::destroy(allocator_ref(), data_ + head_);
        head_ = head_ + 1 == storage_size() ? 0 : head_ + 1;
        --size_;
    }

    template <typename... Args>
    iterator emplace(const_iterator it, Args&&... args) {
        check_position(it);

        if (it == end()) {
            emplace_back(std::forward<Args>(args)...);

            return std::prev(end());
        }

        if (it == begin()) {
            emplace_front(std::forward<Args>(args)...);
            return begin();
        }

        if constexpr (kSafeRotate) {
            size_t pos = it.cur_pos_;

            bool use_front = size_ == capacity_ ? !Extendable : pos < size_ - pos;

            if (use_front) {
                emplace_front(std::forward<Args>(args)...);
                return rotate_inserted(pos, 1, true);
            }
        }

        return insert_values(it.cur_pos_, 1, [&](circular_buffer& tmp) {
            tmp.append(std::forward<Args>(args)...);
        });
    }

    iterator insert(const_iterator it, const value_type& value) {
        return emplace(it, value);
    }

    iterator insert(const_iterator it, value_type&& value) {
        return emplace(it, std::move(value));
    }

    iterator insert(const_iterator it, size_type n, const value_type& value) {
        check_position(it);

        return insert_values(it.cur_pos_, n, [&](circular_buffer& tmp) {
            for (size_t i = 0; i < n; ++i) {
                tmp.append(value);
            }
        });
    }

    template <typename InputIter, buffer_detail::enable_input<InputIter> = true>
    iterator insert(const_iterator it, InputIter first, InputIter last) {
        check_position(it);

        if constexpr (buffer_detail::has_category<InputIter, std::forward_iterator_tag>::value) {
            return insert_values(it.cur_pos_, std::distance(first, last), [&](circular_buffer& tmp) {
                for (; first != last; ++first) {
                    tmp.append(*first);
                }
            });
        } else {
            circular_buffer<T, true, Allocator> values(std::move(first), last, allocator_ref());

            return insert_values(it.cur_pos_, values.size(), [&](circular_buffer& tmp) {
                for (auto& value : values) {
                    tmp.append(std::move_if_noexcept(value));
                }
            });
        }
    }

    iterator insert(const_iterator it, std::initializer_list<T> list) {
        return insert(it, list.begin(), list.end());
    }

    constexpr void resize(size_t new_size, const value_type& value) {
        if (new_size <= size_) {
            truncate(new_size);
        } else {
            if (!Extendable && new_size > capacity_) {
                throw std::length_error("Resize exceeds capacity");
            }

            insert(end(), new_size - size_, value);
        }
    }

    constexpr void resize(size_t new_size) {
        if (new_size <= size_) {
            truncate(new_size);
            return;
        }

        if (!Extendable && new_size > capacity_) {
            throw std::length_error("Resize exceeds capacity");
        }

        size_t count = new_size - size_;
        insert_values(size_, count, [count](circular_buffer& tmp) {
            for (size_t i = 0; i < count; ++i) {
                tmp.append();
            }
        });
    }

private:
    void reallocate(size_type new_cap) {
        circular_buffer tmp(new_cap, allocator_ref());
        tmp.transfer(*this, 0, size_);
        swap_data(tmp);
    }

    constexpr size_type storage_size() const noexcept {
        return capacity_ == 0 ? 0 : capacity_ + kSpare;
    }

    void swap_data(circular_buffer& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(capacity_, other.capacity_);
        std::swap(head_, other.head_);
        std::swap(size_, other.size_);
    }

    constexpr void truncate(size_t n) noexcept {
        while (size_ > n) {
            alloc_traits::destroy(allocator_ref(), std::addressof(back()));
            --size_;
        }
    }

    constexpr void check_position(const_iterator it) const {
        if (it.data_ != data_ || it.head_offset_ != head_ || it.cur_pos_ > size_) {
            throw std::out_of_range("Invalid iterator");
        }
    }

    constexpr size_t capacity_for(size_t n) const {
        if (n <= capacity_) {
            return capacity_;
        }

        if (!Extendable || n > max_size()) {
            throw std::length_error("Buffer capacity exceeded");
        }

        size_t doubled = capacity_ > max_size() / 2 ? max_size() : capacity_ * 2;

        return std::max(n, doubled);
    }

    template <typename... Args>
    void append(Args&&... args) {
        size_t index = head_ + size_;

        if (index >= storage_size()) {
            index -= storage_size();
        }

        alloc_traits::construct(allocator_ref(), data_ + index, std::forward<Args>(args)...);
        ++size_;
    }

    constexpr void transfer(circular_buffer& other, size_t first, size_t last, bool front = false) {
        constexpr bool kSafeMove = noexcept(alloc_traits::construct(allocator_ref(), data_, std::declval<T&&>()));
        using Source = std::conditional_t<kSafeMove || !std::is_copy_constructible_v<T>, T&&, const T&>;

        while (first < last) {
            if (front) {
                push_front(static_cast<Source>(other[--last]));
            } else {
                append(static_cast<Source>(other[first++]));
            }
        }
    }

    iterator rotate_inserted(size_type pos, size_type count, bool front) {
        if (front) {
            return std::rotate(begin(), begin() + count, begin() + (pos + count));
        }

        auto first = begin() + pos;
        std::rotate(first, end() - count, end());
        return first;
    }

    template <typename Fill>
    iterator insert_values(size_t pos, size_t n, Fill fill) {
        if (n == 0) {
            return begin() + pos;
        }

        if (n <= capacity_ - size_ && (pos == size_ || kSafeRotate)) {
            size_t old_size = size_;

            try {
                fill(*this);
            } catch (...) {
                truncate(old_size);
                throw;
            }

            if constexpr (kSafeRotate) {
                if (pos != old_size) {
                    return rotate_inserted(pos, n, false);
                }
            }

            return begin() + pos;
        }

        if (Extendable && n > max_size() - size_) {
            throw std::length_error("Insertion exceeds max_size");
        }

        size_t cap = Extendable ? capacity_for(size_ + n) : capacity_;

        if (n > cap) {
            throw std::length_error("Insertion exceeds capacity");
        }

        size_t start = pos > cap - n ? pos - (cap - n) : 0;
        circular_buffer tmp(cap, allocator_ref());

        fill(tmp);
        tmp.transfer(*this, start, pos, true);
        tmp.transfer(*this, pos, std::min(size_, cap - n));
        swap_data(tmp);

        return begin() + (pos - start);
    }

    template <typename... Args>
    reference emplace_end(bool at_front, Args&&... args) {
        if (size_ < capacity_) {
            if (at_front) {
                size_t index = head_ == 0 ? storage_size() - 1 : head_ - 1;
                alloc_traits::construct(allocator_ref(), data_ + index, std::forward<Args>(args)...);
                head_ = index;
                ++size_;
            } else {
                append(std::forward<Args>(args)...);
            }
        } else if constexpr (Extendable) {
            insert_values(at_front ? 0 : size_, 1, [&](circular_buffer& tmp) {
                tmp.append(std::forward<Args>(args)...);
            });
        } else {
            if (capacity_ == 0) {
                throw std::length_error("Cannot insert into a zero capacity buffer");
            }

            size_t previous = head_ == 0 ? storage_size() - 1 : head_ - 1;

            if constexpr (kSpare) {
                alloc_traits::construct(allocator_ref(), data_ + previous, std::forward<Args>(args)...);
                pointer removed = at_front ? std::addressof(back()) : data_ + head_;
                alloc_traits::destroy(allocator_ref(), removed);
            } else {
                data_[at_front ? previous : head_] = T(std::forward<Args>(args)...);
            }

            head_ = at_front ? previous : (head_ + 1) % storage_size();
        }

        return at_front ? front() : back();
    }
};

template<typename T, bool Extendable, typename Allocator>
void swap(circular_buffer<T, Extendable, Allocator>& lhs,
          circular_buffer<T, Extendable, Allocator>& rhs) noexcept(noexcept(lhs.swap(rhs)))
{
    lhs.swap(rhs);
}
