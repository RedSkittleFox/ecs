#pragma once
#include <cassert>
#include <unordered_map>
#include <stdexcept>

class owner
{
    struct allocation
    {
        void* memory;
        std::size_t size;
        std::size_t alignment;
    };

    std::unordered_map<void*, allocation> allocations_;

public:
    ~owner() noexcept
    {
        assert(std::empty(allocations_));
    }

    [[nodiscard]] bool cleared() const noexcept
    {
        return std::empty(allocations_);
    }

    [[nodiscard]] void* allocate(std::size_t size, std::size_t alignment)
    {
        void* mem = std::aligned_alloc(alignment, size);
        allocations_.emplace(mem, allocation{ mem, size, alignment });
        return mem;
    }

    void deallocate(void* memory, std::size_t size, std::size_t alignment)
    {
        if (memory == nullptr)
            return;

        const auto r = allocations_.find(memory);

        if ( r == std::end(allocations_))
            throw std::runtime_error("Trying to release memory we don't own.");

        if ( r->second.size != size )
            throw std::runtime_error("Deallocation size mismatch.");

        if ( r->second.alignment != alignment )
            throw std::runtime_error("Deallocation alignment mismatch.");

        std::free(memory);

        allocations_.erase(r);
    }
};

struct owner_proxy
{
    static void* allocate(owner* owner, std::size_t size, std::size_t alignment)
    {
        return owner->allocate(size, alignment);
    }

    static void deallocate(owner* owner, void* ptr, std::size_t size, std::size_t alignment)
    {
        return owner->deallocate(ptr, size, alignment);
    }
};