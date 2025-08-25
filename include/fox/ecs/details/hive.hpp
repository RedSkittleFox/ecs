#pragma once

#include <array>
#include <bitset>

#include <fox/ecs/details/utilities.hpp>
#include <fox/ecs/details/unique_ptr.hpp>
#include <fox/ecs/details/dynamic_array.hpp>

namespace fox::ecs::details
{
    template<class T, std::size_t ChunkSize, class Owner, concepts::owner_proxy<Owner> Proxy>
    class hive
    {
        struct free_node_not_padded
        {
            std::uint16_t next_chunk;
            std::uint16_t next_pos;
        };

        // MSVC does not respect [[no_unique_address]]
        struct free_node_padded
        {
            std::uint16_t next_chunk;
            std::uint16_t next_pos;
            std::array<
                std::uint8_t,
                (sizeof(T) > sizeof(free_node_not_padded) ? sizeof(T) - sizeof(free_node_not_padded) : 0)
            > padding;
        };

        using free_node = std::conditional_t<
            (sizeof(T) > sizeof(free_node_not_padded)),
            free_node_padded,
            free_node_not_padded
        >;

        static constexpr std::uint16_t free_node_npos = std::numeric_limits<std::uint16_t>::max();

        struct storage
        {
            // TODO: Is it more cache efficient when stored directly before the data?
            std::bitset<ChunkSize> free_set;
            alignas(std::max(alignof(T), alignof(free_node))) std::array<free_node, ChunkSize> data;
        };

    public:
        using owner_type = Owner;

    private:
        dynamic_array<unique_ptr<storage, owner_type, Proxy>, owner_type, Proxy> chunks_;
        free_node first_free_;

    public:
        hive()
            : first_free_(free_node_npos )
        {}

        hive(owner_type* owner, const hive& other)
            : chunks_(owner, std::size(other.chunks_))
            , first_free_(other.first_free_)
        {
            for (std::size_t i{}, s{chunks_.size()}; i < s; ++i)
            {
                auto& src = other.chunks_[i];
                auto& dst = chunks_[i];

                dst.move_from(owner, unique_ptr<storage, owner_type, Proxy>(owner, std::in_place));
                dst->free_set = src->free_set;

                if constexpr (std::is_trivially_copy_constructible_v<T>)
                {
                    std::uninitialized_copy(
                        std::begin(src->data), std::end(src->data), std::begin(dst->data));
                }
                else
                {
                    for (std::size_t j{}; j < ChunkSize; ++j)
                    {
                        if (src->free_set.test(j) == false)
                            continue;

                        auto src_ptr = std::bit_cast<const T*>(std::data(src->data)) + j;
                        auto dst_ptr = std::bit_cast<T*>(std::data(dst->data)) + j;

                        if constexpr (details::uses_owner_v<T, Owner>)
                        {
                            std::construct_at(dst_ptr, owner, *src_ptr);
                        }
                        else
                        {
                            std::construct_at(dst_ptr, *src_ptr);
                        }
                    }
                }
            }
        }

        hive(hive&& other) noexcept
            : chunks_(std::move(other.chunks_))
            , first_free_(std::exchange(other.first_free_, { free_node_npos, 0 }))
        {}

        hive& operator=(const hive&) = delete;

        hive& copy_from(Owner* owner, const hive& other)
        {
            this->clear(owner);
            this->move_from(owner, hive(owner, other));
            return *this;
        }

        hive& operator=(hive&& other) noexcept = delete;

        hive& move_from(Owner* owner, hive&& other) noexcept
        {
            this->clear(owner);

            chunks_.move_from(owner, std::move(other.chunks_));
            first_free_ = std::exchange(other.first_free_, { free_node_npos, 0 });

            return *this;
        }

#ifndef NDEBUG
        ~hive() noexcept
        {
            assert(chunks_.capacity() == 0 && "Memory not deallocated properly.");
        }
#else
        ~hive() noexcept = default;
#endif

    public:
        void clear(owner_type* owner)
        {
            for (std::size_t i{}; i < chunks_.size(); ++i)
            {
                auto& s = chunks_[i];

                if constexpr (details::uses_owner_v<T, Owner> || !std::is_trivially_destructible_v<T>)
                {
                    for (std::size_t j{}; j < ChunkSize; ++j)
                    {
                        // Current slot is free
                        if ( s->free_set.test(j) == false)
                            continue;

                        // Free the non-free slot
                        auto ptr = std::bit_cast<T*>(std::data(s->data)) + j;
                        if constexpr (details::uses_owner_v<T, Owner>)
                        {
                            ptr->clear(owner);
                        }
                        std::destroy_at(ptr);
                    }
                }

                s.clear(owner);
            }

            chunks_.clear(owner);
            first_free_.next_chunk = free_node_npos;
        }

        [[nodiscard]] std::size_t capacity() const noexcept
        {
            return chunks_.size() * ChunkSize;
        }

        [[nodiscard]] std::size_t size() const noexcept
        {
            std::size_t count{};
            for (const auto& chunk : chunks_)
            {
                count += chunk->free_set.count();
            }
            return count;
        }

        [[nodiscard]] bool test(std::size_t n) const noexcept
        {
            assert(n < this->capacity() && "Index is out of range.");
            return chunks_[n / ChunkSize]->free_set.test(n % ChunkSize);
        }

        [[nodiscard]] bool empty() const noexcept
        {
            return this->size() == 0;
        }

    public:
        [[nodiscard]] T& operator[](std::size_t n) noexcept
        {
            return std::bit_cast<T*>(std::data(chunks_[n / ChunkSize]->data))[n % ChunkSize];
        }

        [[nodiscard]] T& operator[](std::size_t n) const noexcept
        {
            return std::bit_cast<T*>(std::data(chunks_[n / ChunkSize]->data))[n % ChunkSize];
        }

    public:
        template<class... Args>
        [[nodiscard]] std::size_t emplace(owner_type* owner, Args&&... args)
            requires (std::constructible_from<T, owner_type*, Args&&...> || std::constructible_from<T, Args&&...>)
        {
            // Allocate new chunk
            if ( first_free_.next_chunk == free_node_npos )
            {
                const auto chunk_pos = static_cast<std::uint16_t>(std::size(chunks_));
                storage* s = chunks_.emplace_back(owner, std::in_place).get();
                free_node* ptr = std::bit_cast<free_node*>(std::data(s->data));

                first_free_.next_chunk = chunk_pos;
                first_free_.next_pos = 0;

                for (std::uint16_t i{}; i < ChunkSize; ++i)
                {
                    std::construct_at(ptr + i, chunk_pos, i + 1);
                }

                ptr[ChunkSize - 1].next_chunk = free_node_npos;
            }

            const std::size_t new_pos = first_free_.next_chunk * ChunkSize + first_free_.next_pos;
            auto& chunk = chunks_[first_free_.next_chunk];
            chunk->free_set.set(first_free_.next_pos, true);

            free_node* ptr
                = std::bit_cast<free_node*>(std::data(chunk->data))
                + first_free_.next_pos;

            first_free_ = *ptr;

            std::destroy_at(ptr);
            if constexpr ( std::constructible_from<T, owner_type*, Args&&...> )
            {
                std::construct_at(std::bit_cast<T*>(ptr), owner, std::forward<Args>(args)... );
            }
            else
            {
                std::construct_at(std::bit_cast<T*>(ptr), std::forward<Args>(args)... );
            }

            return new_pos;
        }

        void erase(owner_type* owner, std::size_t n) noexcept
        {
            free_node fn;
            fn.next_chunk = n / ChunkSize;
            fn.next_pos = n % ChunkSize;

            auto& chunk = chunks_[fn.next_chunk];
            T* ptr = std::bit_cast<T*>(std::data(chunk->data)) + fn.next_pos;

            if constexpr ( details::uses_owner_v<T, Owner> )
            {
                ptr->clear(owner);
            }

            std::destroy_at(ptr);

            chunk->free_set.set(fn.next_pos, false);

            std::construct_at(reinterpret_cast<free_node*>(ptr), first_free_);
            first_free_ = fn;
        }
    };
}