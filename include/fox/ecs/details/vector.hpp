#pragma once

#include <cstddef>
#include <memory>
#include <utility>

#include <fox/ecs/details/dynamic_array.hpp>
#include <fox/ecs/details/utilities.hpp>

namespace fox::ecs::details
{
    template<class T, class Owner, concepts::owner_proxy<Owner> Proxy>
    class vector
    {
    public:
        using owner_type = Owner;
        using value_type = T;
    
        private:
        T* begin_;
        T* end_;
        T* memory_end_;

    private:
        T* allocate(Owner* owner, std::size_t size)
        {
            return static_cast<T*>(Proxy::allocate(owner, sizeof(T) * size, alignof(T)));
        }

        void deallocate(Owner* owner, std::size_t size, void* ptr)
        {
            Proxy::deallocate(owner, ptr, sizeof(T) * size, alignof(T));
        }

    public:
        vector()
            : begin_(nullptr)
            , end_(nullptr)
            , memory_end_(nullptr)
        {}

        vector(const vector&) = delete;

        vector(Owner* owner, const vector& other)
            : begin_(this->allocate(owner, other.capacity()))
            , end_(std::uninitialized_copy(other.begin_, other.end_, this->begin_))
            , memory_end_(begin_ + other.capacity())
        {}

        vector(vector&& other) noexcept
            : begin_(std::exchange(other.begin_, nullptr))
            , end_(std::exchange(other.end_, nullptr))
            , memory_end_(std::exchange(other.memory_end_, nullptr))
        {}

        vector& operator=(const vector&) = delete;

        vector& copy_from(Owner* owner, const vector& other)
        {
            this->clear(owner);

            auto cap = other.capacity();
            begin_ = this->allocate(owner, cap);
            end_ = std::uninitialized_copy(other.begin_, other.end_, this->begin_);
            memory_end_ = begin_ + cap;

            return *this;
        }

        vector& operator=(vector&& other) noexcept = delete;

        vector& move_from(Owner* owner, vector&& other) noexcept
        {
            this->clear(owner);

            begin_ = std::exchange(other.begin_, nullptr);
            end_ = std::exchange(other.end_, nullptr);
            memory_end_ = std::exchange(other.memory_end_, nullptr);

            return *this;
        }

#ifndef NDEBUG
        ~vector() noexcept
        {
            assert(begin_ == nullptr && end_ == nullptr && "Memory not deallocated properly.");
        }
#else
        ~vector() noexcept = default;
#endif

    public:
        void clear(Owner* owner) noexcept
        {
            if ( begin_ == nullptr )
                return;

            static_assert(concepts::uses_owner<dynamic_array<uint32_t, Owner, Proxy>, Owner>);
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

            this->deallocate(owner, this->capacity(), begin_);
            begin_ = end_ = memory_end_ = nullptr;
        }

        [[nodiscard]] std::size_t size() const noexcept
        {
            return end_ - begin_;
        }

        [[nodiscard]] std::size_t capacity() const noexcept
        {
            return memory_end_ - begin_;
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
            if ( end_ == memory_end_ )
            {
                const auto cap = this->capacity();
                const auto new_cap = cap == 0 ? 1 : cap * 2;
                T* new_begin = this->allocate(owner, new_cap);
                end_ = relocate(owner, begin_, end_, new_begin);
                this->deallocate(owner, cap, begin_);
                begin_ = new_begin;
                memory_end_ = begin_ + new_cap;
            }

            if constexpr ( std::constructible_from<T, Owner*, Args...>  )
            {
                return *std::construct_at(end_++, owner, std::forward<Args>(args)...);
            }
            else
            {
                return *std::construct_at(end_++, std::forward<Args>(args)...);
            }
        }

        void pop_back(Owner* owner)
        {
            assert(this->size() != 0 && "vector is empty.");

            --end_;

            if constexpr ( details::uses_owner_v<T, Owner> )
            {
                end_->clear(owner);
            }

            std::destroy_at(end_);
        }

        void resize(Owner* owner, std::size_t size)
        {
            const auto cur_size = this->size();

            if ( cur_size == size )
                return;

            if ( cur_size < size )
            {
                auto new_begin = this->allocate(owner, size); // TODO: Should the capacity be different?

                end_ = details::relocate(owner, begin_, end_, new_begin);

                this->deallocate(owner, this->capacity(), begin_);
                this->memory_end_ = end_;
                begin_ = new_begin;
            }
            else if (cur_size > size)
            {
                auto new_end = this->begin_ + size;

                for (; end_ != new_end; --end_)
                {
                    auto ptr = end_ - 1;
                    if constexpr (details::uses_owner_v<T, Owner>)
                    {
                        ptr->clear(owner);
                    }

                    std::destroy_at(ptr);
                }
            }
        }
    };
}