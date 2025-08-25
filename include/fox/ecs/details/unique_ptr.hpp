#pragma once

#include <fox/ecs/details/utilities.hpp>

namespace fox::ecs::details
{
    template<class T, class Owner, concepts::owner_proxy<Owner> Proxy>
    class unique_ptr
    {
    public:
        using owner_type = Owner;
        using element_type = T;
        using pointer = std::remove_reference_t<T>*;

    private:
        T* ptr_;

    private:
        T* allocate(Owner* owner)
        {
            return static_cast<T*>(Proxy::allocate(owner, sizeof(T), alignof(T)));
        }

        void deallocate(Owner* owner, T* ptr)
        {
            return Proxy::deallocate(owner, static_cast<void*>(ptr), sizeof(T), alignof(T));
        }

    public:
        unique_ptr()
            : ptr_(nullptr)
        {}

        template<class... Args>
        unique_ptr(Owner* owner, std::in_place_t, Args&&... args)
            requires (std::constructible_from<T, Owner*, Args...> || std::constructible_from<T, Args...>)
            : ptr_(allocate(owner))
        {
            if constexpr (std::constructible_from<T, Owner*, Args...>)
            {
                std::construct_at(ptr_, owner, std::forward<Args>(args)...);
            }
            else
            {
                std::construct_at(ptr_, std::forward<Args>(args)...);
            }
        }

        unique_ptr(const unique_ptr&) = delete;

        unique_ptr(unique_ptr&& other) noexcept
            : ptr_(std::exchange(other.ptr_, nullptr))
        {}

        unique_ptr& operator=(const unique_ptr&) = delete;

        unique_ptr& operator=(unique_ptr&&) noexcept = delete;

        unique_ptr& move_from(Owner* owner, unique_ptr&& other) noexcept
        {
            this->clear(owner);

            ptr_ = std::exchange(other.ptr_, nullptr);

            return *this;
        }

#ifndef NDEBUG
        ~unique_ptr() noexcept
        {
            assert(ptr_ == nullptr && "Failed to deallocate pointer using clear.");
        }
#else
        ~unique_ptr() noexcept = default;
#endif

        template<class... Args>
        void assign(Owner* owner, Args&&... args)
            requires (std::constructible_from<T, Owner*, Args...> || std::constructible_from<T, Args...>)
        {
            this->clear(owner);
            ptr_ = allocate(owner);
            if constexpr (std::constructible_from<T, Owner*, Args...>)
            {
                std::construct_at(ptr_, owner, std::forward<Args>(args)...);
            }
            else
            {
                std::construct_at(ptr_, std::forward<Args>(args)...);
            }
        }

    public:
        void clear(Owner* owner)
        {
            if ( ptr_ != nullptr )
            {
                if constexpr (uses_owner_v<T, Owner>)
                {
                    ptr_->clear(owner);
                }

                std::destroy_at(ptr_);
            }

            this->deallocate(owner, ptr_);
            ptr_ = nullptr;
        }

        [[nodiscard]] T& operator*() const noexcept
        {
            return *ptr_;
        }

        [[nodiscard]] T* operator->() const noexcept
        {
            return ptr_;
        }

        [[nodiscard]] T* get() const noexcept
        {
            return ptr_;
        }
    };
}