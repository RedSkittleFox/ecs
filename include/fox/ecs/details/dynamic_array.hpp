#pragma once

#include <utility>
#include <cassert>
#include <memory>
#include <version>

#include <fox/ecs/details/utilities.hpp>

namespace fox::ecs::details
{
    template<class T, class Owner, concepts::owner_proxy<Owner> Proxy>
    class dynamic_array
    {
    public:
        using owner_type = Owner;
        using value_type = T;

    private:
        T* begin_;
        T* end_;

    private:
        T* allocate(Owner* owner, std::size_t size)
        {
            return static_cast<T*>(Proxy::allocate(owner, sizeof(T) * size, alignof(T)));
        }

        void deallocate(Owner* owner, std::size_t size, T* ptr)
        {
            Proxy::deallocate(owner, static_cast<void*>(ptr), sizeof(T) * size, alignof(T));
        }

    public:
        dynamic_array()
            : begin_(nullptr)
            , end_(nullptr)
        {}

        dynamic_array(const dynamic_array&) = delete;

        dynamic_array(Owner* owner, std::size_t size)
            : begin_(this->allocate(owner, size))
            , end_((assert(begin_), std::uninitialized_default_construct_n(begin_, size)))
        {}

        dynamic_array(Owner* owner, const dynamic_array& other)
            : begin_(this->allocate(owner, other.size()))
            , end_(std::uninitialized_copy(other.begin_, other.end_, this->begin_))
        {}

        dynamic_array(dynamic_array&& other) noexcept
            : begin_(std::exchange(other.begin_, nullptr))
            , end_(std::exchange(other.end_, nullptr))
        {}

        dynamic_array& operator=(const dynamic_array&) = delete;

        dynamic_array& copy_from(Owner* owner, const dynamic_array& other)
        {
            this->clear(owner);

            begin_ = this->allocate(owner, other.size());
            end_ = std::uninitialized_copy(other.begin_, other.end_, this->begin_);

            return *this;
        }

        dynamic_array& operator=(dynamic_array&& other) noexcept = delete;

        dynamic_array& move_from(Owner* owner, dynamic_array&& other) noexcept
        {
            this->clear(owner);

            begin_ = std::exchange(other.begin_, nullptr);
            end_ = std::exchange(other.end_, nullptr);

            return *this;
        }

#ifndef NDEBUG
        ~dynamic_array() noexcept
        {
            assert(begin_ == nullptr && end_ == nullptr && "Memory not deallocated properly.");
        }
#else
        ~dynamic_array() noexcept = default;
#endif

    public:
        void clear(Owner* owner) noexcept
        {
            if ( begin_ == nullptr )
                return;

            if constexpr (uses_owner_v<T, Owner>)
            {
                for ( auto it = begin_; it != end_; ++it )
                {
                    it->clear(owner);
                    std::destroy_at(it);
                }
            }
            else
            {
                std::destroy(begin_, end_);
            }

            this->deallocate(owner, this->size(), begin_);
            begin_ = end_ = nullptr;
        }

        [[nodiscard]] std::size_t size() const noexcept
        {
            return end_ - begin_;
        }

        [[nodiscard]] std::size_t capacity() const noexcept
        {
            return this->size();
        }

        [[nodiscard]] T& operator[](std::size_t n) noexcept
        {
            assert(n < this->size() && "Index is out of range.");
            return this->begin_[n];
        }

        [[nodiscard]] const T& operator[](std::size_t n) const noexcept
        {
            assert(n < this->size() && "Index is out of range.");
            return this->begin_[n];
        }

        void push_back(Owner* owner, const T& v)
            requires (std::is_copy_constructible_v<T>)
        {
            this->emplace_back(owner, v);
        }

        void push_back(Owner* owner, T&& v)
            requires (std::is_move_constructible_v<T>)
        {
            this->emplace_back(owner, std::move(v));
        }

        template<class... Args>
        T& emplace_back(Owner* owner, Args&&... args)
            requires ( std::constructible_from<T, Owner*, Args...> || std::constructible_from<T, Args...> )
        {
            T* new_begin = static_cast<T*>(this->allocate(owner, this->size() + 1));

            auto new_end = relocate(owner, this->begin_, this->end_, new_begin);

            if constexpr(std::constructible_from<T, Owner*, Args...>)
            {
                std::construct_at(new_end, owner, std::forward<Args>(args)...);
            }
            else
            {
                std::construct_at(new_end, std::forward<Args>(args)...);
            }

            this->deallocate(owner, this->size(), begin_);
            begin_ = new_begin;
            end_ = new_end + 1;
            return *new_end;
        }

        void pop_back(Owner* owner)
        {
            assert(this->size() != 0 && "Array is empty.");

            T* new_begin = this->allocate(owner, this->size() - 1);

            T* last = this->end_ - 1;
            std::destroy_at(last);

            end_ = relocate(owner, this->begin_, last, new_begin);
            this->deallocate(owner, 1 + last - begin_, begin_);
            begin_ = new_begin;
        }

    public:
        [[nodiscard]] T* begin() noexcept
        {
            return begin_;
        }

        [[nodiscard]] const T* begin() const noexcept
        {
            return begin_;
        }

        [[nodiscard]] T* end() noexcept
        {
            return end_;
        }

        [[nodiscard]] const T* end() const noexcept
        {
            return end_;
        }
    };
}
