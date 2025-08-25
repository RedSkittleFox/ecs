#pragma once

#include <version>
#include <memory>
#include <utility>
#include <cstring>

namespace fox::ecs::details
{
    namespace concepts
    {
        template<class T, class Owner>
        concept uses_owner = requires(Owner* owner, T& v)
        {
            typename T::owner_type;
            requires std::same_as<typename T::owner_type, Owner>;
            { v.clear(owner) } -> std::same_as<void>;
        };

        template<class T, class Owner>
        concept owner_proxy = requires(Owner* owner, std::size_t v, void* ptr)
        {
            { T::allocate(owner, v, v) } -> std::same_as<void*>;
            { T::deallocate(owner, ptr, v, v) } -> std::same_as<void>;
        };
    }

    template<class T, class Owner>
    struct uses_owner : std::bool_constant<concepts::uses_owner<T, Owner>> {};

    template<class T, class Owner>
    constexpr bool uses_owner_v = uses_owner<T, Owner>::value;

    template<class Owner, class T>
    T* uninitialized_copy([[maybe_unused]] Owner* owner, T* first, T* last, T* d_first)
    {
        if constexpr ( uses_owner_v<T, Owner> )
        {
            for ( ; first != last; ++first, ++d_first )
            {
                std::construct_at(d_first, owner, *first);
            }

            return d_first;
        }
        else
        {
            return std::uninitialized_copy(first, last, d_first);
        }
    }

    template<class Owner, class T>
    T* relocate([[maybe_unused]] Owner* owner, T* first, T* last, T* d_first)
    {
        if constexpr ( uses_owner_v<T, Owner> )
        {
            for ( ; first != last; ++first, ++d_first )
            {
                std::construct_at(d_first, std::move(*first));
                std::destroy_at(first);
            }

            return d_first;
        }
        else
        {
#if __cpp_trivial_relocatability >= 202502L
            return std::relocate(first, last, d_first);
#else
            if constexpr (
                ( std::is_trivially_copy_constructible_v<T> && std::is_trivially_destructible_v<T> ) ||
                ( std::is_trivially_default_constructible_v<T> && std::is_trivially_copy_assignable_v<T> && std::is_trivially_destructible_v<T>) ||
                ( std::is_trivially_default_constructible_v<T> && std::is_trivially_move_assignable_v<T> && std::is_trivially_destructible_v<T> ) ||
                ( std::is_trivially_move_constructible_v<T> && std::is_trivially_destructible_v<T> )  )
            {
                const std::size_t count = last - first;
                std::memcpy(d_first, first, count * sizeof(T));
                return d_first + count;
            }
            else
            {
                for ( ; first != last; ++first, ++d_first )
                {
                    std::construct_at(d_first, std::move(*first));
                    std::destroy_at(first);
                }

                return d_first;
            }
#endif
        }
    }
}