#pragma once

#include <bit>
#include <cstdint>
#include <limits>
#include <print>

#include <fox/ecs/definitions.hpp>
#include <fox/ecs/details/utilities.hpp>
#include <fox/ecs/details/dynamic_array.hpp>
#include <fox/ecs/details/vector.hpp>
#include <fox/ecs/details/component_type.hpp>
#include <utility>


namespace fox::ecs::details
{
    template<class Ecs, concepts::owner_proxy<Ecs> Proxy>
    class soa_archetype
    {
    public:
        using owner_type = Ecs;

        // This structure is responsible for managing the component storage in "structure of arrays" way.
        // Storage is implemented in a way bump allocators work. Once we run out of space we allocate additional
        // buffer with the size increased by the growth factor. The components are stored in a contiguous way.
        // This has the benefit of a faster iteration but removing components is more expensive. We take the last
        // component from the storage and move it to fill the empty space.
        //
        // entity_info_bump_storage stores component id's. This allows us to easily relocate the entity placements
        // if the entity is relocated from the end due to other entity deletion or relocation to new archetype.
        // We simply use that ID to update the new archetype and position within the archetype in the global entity
        // free list map.
        //
        // The growth factor per component type can be customized through the API. The growth factor per
        // archetype is described more in depth below. All corresponding chunk sizes are the same across components.
        // The size of the chunk is stored together with entity-ids storage.
        //
        // Chunks are not immediately deleted, we add some leeway to avoid an edge case where deleting and adding one
        // entity of a given archetype would keep causing memory deallocation and allocation.
        struct component_bump_storage
        {
            const component_type* type_info;
            std::uint32_t size;
            std::uint32_t alignment;

            vector<void*, owner_type, Proxy> storage;
        };

        archetype_mask mask_;
        std::uint32_t archetype_id_;

        // This is taken from the smallest growth factor amongst the components that
        // create this archetype. The reasoning is that the if the component is rare (specified by user)
        // then the growth of entire archetype will be as rare as that of this component.
        std::uint16_t allocation_chunk_size_;

        std::uint32_t num_entities_;
        vector<dynamic_array<entity_id, Ecs, Proxy>, owner_type, Proxy> entity_ids_;
        dynamic_array<component_bump_storage, owner_type, Proxy> components_;

        // A vector of children that allows us to quickly locate sister archetypes - archetypes that contain current
        // types. This way the "views" are much cheaper to store.
        vector<soa_archetype*, owner_type, Proxy> soa_children_;

    public:
        soa_archetype() = delete;

        soa_archetype(owner_type* owner, archetype_mask archetype_mask, std::uint32_t archetype_id)
            : mask_(archetype_mask)
            , archetype_id_(archetype_id)
            , allocation_chunk_size_(std::numeric_limits<std::uint16_t>::max())
            , num_entities_(0)
            , components_(owner, std::popcount(std::to_underlying(archetype_mask)))
        {

        }

        soa_archetype(const soa_archetype&) = delete;

        soa_archetype(owner_type* owner, const soa_archetype& other)
            : mask_(other.mask_)
            , archetype_id_(other.archetype_id_)
            , allocation_chunk_size_(other.allocation_chunk_size_)
            , entity_ids_(owner, other.entity_ids_)
            , components_(owner, other.components_)
            , soa_children_(owner, other.soa_children_)
        {}

        soa_archetype(soa_archetype&& other) noexcept = default;

        soa_archetype& operator=(const soa_archetype& other) noexcept = delete;

        soa_archetype& copy_from(owner_type* owner, const soa_archetype& other)
        {
            this->clear(owner);

            allocation_chunk_size_ = other.allocation_chunk_size_;
            entity_ids_.copy_from(owner, other.entity_ids_);
            components_.copy_from(owner, other.components_);
            soa_children_.copy_from(owner, other.soa_children_);

            return *this;
        }

        soa_archetype& operator=(soa_archetype&& other) noexcept = delete;

        soa_archetype& move_from(owner_type* owner, soa_archetype&& other) noexcept
        {
            this->clear(owner);
            
            allocation_chunk_size_ = std::exchange(other.allocation_chunk_size_, 0);

            entity_ids_.move_from(owner, other.entity_ids_);
            components_.move_from(owner, other.components_);
            soa_children_.move_from(owner, other.soa_children_);

            return *this;
        }

        ~soa_archetype() noexcept = default;

        void clear(owner_type* owner)
        {
            entity_ids_.clear(owner);
            soa_children_.clear(owner);

            // Destroy entities
            for (std::size_t i{}, is{components_.size()}; i < is; ++i)
            {
                component_bump_storage& c = components_[i];

                for ( std::size_t j{}, js{num_entities_ / allocation_chunk_size_}; j < js; ++j)
                {
                    auto ptr = c.storage[j];
                    c.type_info->range_destructor( ptr, allocation_chunk_size_);
                    Proxy{}.deallocate(owner,  ptr, allocation_chunk_size_ * c.size, c.alignment);
                }

                // Delete the remaining entities
                if ( auto remainder = num_entities_ % allocation_chunk_size_; c.storage.size() != 0 && remainder != 0)
                {
                    auto ptr = c.storage[c.storage.size() - 1];
                    c.type_info->range_destructor(ptr, remainder);
                    Proxy{}.deallocate(owner, ptr, allocation_chunk_size_ * c.size, c.alignment);
                }

                c.storage.clear(owner);
            }

            components_.clear(owner);
        }

    public:
        void setup_component([[maybe_unused]] owner_type* owner, component_id id, const component_type* type_info)
        {
            auto& cmp = components_[this->local_component_id(id)];
            cmp.type_info = type_info;
            cmp.size = type_info->size();
            cmp.alignment = type_info->alignment();

            allocation_chunk_size_ = std::min(allocation_chunk_size_, static_cast<std::uint16_t>(type_info->chunk_size()));
            assert(allocation_chunk_size_ != 0 && "Chunk size is 0");
        }

    private:
        [[nodiscard]] static std::uint32_t to_local_entity_id(std::uint16_t chunk, std::uint16_t position)
        {
            return static_cast<std::uint32_t>(chunk) << 16 | static_cast<std::uint32_t>(position);
        }

        [[nodiscard]] static std::pair<std::uint16_t, std::uint16_t> from_local_entity_id(std::uint32_t local_entity_id)
        {
            return std::make_pair(static_cast<std::uint16_t>(local_entity_id >> 16), static_cast<std::uint16_t>(local_entity_id & 0xffff));
        }

        [[nodiscard]] std::pair<entity_id, std::uint32_t>
        relocate_entity(std::uint32_t local_entity_id_to, std::uint32_t local_entity_id_from)
        {
            return {};
        }

        [[nodiscard]] std::pair<entity_id, std::uint32_t>
        replace_entity(std::uint32_t local_entity_id_to, std::uint32_t local_entity_id_from)
        {
            auto [chunk_to, pos_to] = from_local_entity_id(local_entity_id_to);
            auto [chunk_from, pos_from] = from_local_entity_id(local_entity_id_from);

            for(std::size_t i{}, s{components_.size()}; i < s; ++i)
            {
                component_bump_storage& cmp = components_[i];

                auto to_ptr = get_component_ptr(i, chunk_to, pos_to);
                auto from_ptr = get_component_ptr(i, chunk_from, pos_from);
                
                cmp.type_info->call_replace_assignment_operator(to_ptr, from_ptr);
            }

            auto from_id = this->entity_ids_[chunk_from][pos_from];
            this->entity_ids_[chunk_to][pos_to] = from_id;

            return { from_id, local_entity_id_to };
        }

    private:
        [[nodiscard]] std::uint32_t allocate_entity(owner_type* owner, entity_id id)
        {
            // Check if we have to allocate another chunk
            if ( num_entities_ % allocation_chunk_size_ == 0 )
            {
                entity_ids_.emplace_back(owner, allocation_chunk_size_);

                for ( std::size_t i{}; i < components_.size(); ++i )
                {
                    auto& comp = components_[i];
                    comp.storage.emplace_back(owner, Proxy{}.allocate(owner, allocation_chunk_size_ * comp.size, comp.alignment));
                }
            }

            auto buffer = num_entities_ / allocation_chunk_size_;
            auto index = num_entities_ % allocation_chunk_size_;
            entity_ids_[buffer][index] = id;

            num_entities_ = num_entities_ + 1;

            return to_local_entity_id(buffer, index);
        }

        void deallocate_entity(owner_type* owner)
        {
            // This deallocates the storage owned by the last entity

            assert(num_entities_ != 0);

            num_entities_ = num_entities_ - 1;

            if (num_entities_ % allocation_chunk_size_ != 0)
                return;

            entity_ids_.pop_back(owner);
            for (std::size_t i{}, s{ components_.size() }, buffer_index { entity_ids_.size() }; i < s; ++i)
            {
                auto& cmp = components_[i];
                auto ptr = cmp.storage[buffer_index];
                cmp.storage.pop_back(owner);
                Proxy{}.deallocate(owner, ptr, allocation_chunk_size_ * cmp.size, cmp.alignment);
            }
        }

        [[nodiscard]] void* get_component_ptr(std::uint32_t local_component_id, std::uint32_t local_entity_id)
        {
            auto [buffer, index] = from_local_entity_id(local_entity_id);
            return get_component_ptr(local_component_id, buffer, index);
        }

        [[nodiscard]] void* get_component_ptr(std::uint32_t local_component_id, std::uint16_t buffer, std::uint16_t index)
        {
            auto& cmp = components_[local_component_id];
            return reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(cmp.storage[buffer]) + index * cmp.size);
        }

    public:
        [[nodiscard]] uint32_t default_construct_entity(owner_type* owner, entity_id id)
        {
            auto local_entity_id = allocate_entity(owner, id);

            auto [buffer, index] = from_local_entity_id(local_entity_id);

            for (std::size_t i{}, s{ components_.size() }; i < s; ++i)
            {
                auto& cmp = components_[i];
                cmp.type_info->call_default_constructor(get_component_ptr(i, buffer, index));
            }

            return local_entity_id;
        }

        template<class... Args>
        [[nodiscard]] std::tuple<std::uint32_t, Args*...> manually_construct_entity(owner_type* owner, entity_id id, const std::array<component_id, sizeof...(Args)>& component_ids)
        {
            return [&]<std::size_t... Is>(std::index_sequence<Is...>)
            {
                return manually_construct_entity<Args...>(owner, id, { local_component_id(component_ids[Is])... });
            }(std::index_sequence_for<Args...>{});
        }

        template<class... Args>
        [[nodiscard]] std::tuple<std::uint32_t, Args*...> manually_construct_entity(owner_type* owner, entity_id id, const std::array<std::uint32_t, sizeof...(Args)>& local_component_ids)
        {
            auto local_entity_id = allocate_entity(owner, id);

            using return_t = std::tuple<std::uint32_t, Args*...>;
            auto [buffer, index] = from_local_entity_id(local_entity_id);

            return [&]<std::size_t... Is>(std::index_sequence<Is...>)
            {
                return return_t{ local_entity_id, (static_cast<std::tuple_element_t<Is + 1, return_t>>(get_component_ptr(local_component_ids[Is], buffer, index)))... };
            }(std::index_sequence_for<Args...>{});
        }

        std::pair<entity_id, std::uint32_t> destroy_entity(owner_type* owner, std::uint32_t local_entity_id) noexcept
        {
            std::pair<entity_id, std::uint32_t> r{ invalid_entity_id, 0 };
            auto [buffer, index] = from_local_entity_id(local_entity_id);

            std::uint32_t entity_index = buffer * allocation_chunk_size_ + index;

            // Current entity is not the last one, we can do relocation
            if ( entity_index + 1 != num_entities_ )
            {
                auto from_chunk = entity_ids_.size() - 1; // last chunk id
                auto from_index = (num_entities_ - 1) % allocation_chunk_size_; // last index in that buffer
                auto from_local_entity_id = to_local_entity_id(from_chunk, from_index);
                r = replace_entity(local_entity_id, from_local_entity_id);
            }
            else
            {
                for (std::size_t i{}, s{ components_.size() }; i < s; ++i)
                {
                    auto& cmp = components_[i];
                    cmp.type_info->call_destructor(get_component_ptr(i, buffer, index));
                }
            }

            deallocate_entity(owner);

            return r;
        }

        [[nodiscard]] uint32_t transfer_and_default_construct_entity(owner_type* owner, std::uint32_t local_entity_id, soa_archetype& destination)
        {
            auto [buffer, index] = from_local_entity_id(local_entity_id);

            for (std::size_t i{}, s{ components_.size() }; i < s; ++i)
            {
                auto& cmp = components_[i];
                cmp.type_info->call_default_constructor(get_component_ptr(i, buffer, index));
            }

            return local_entity_id;
        }

    public:
        [[nodiscard]] std::size_t size() const noexcept
        {
            return std::size(components_);
        }

        [[nodiscard]] const component_type* nth_component_type(std::uint32_t local_component_id)
        {
            return components_[local_component_id].type_info;
        }

        [[nodiscard]] std::uint32_t local_component_id(component_id id)
        {
            // Compute the position of the component storage in this archetype
            // based on the global component id.

            // Example:
            // Mask is 0b0110
            // We want to know at which position is component with id 2 (0b0100)
            // ~0b0000 => 0b1111
            // 0b1111 << (ID + 1) => 0b1000
            // ~0b1000 => 0b0111
            // MASK & 0b0111 => 0b0110
            // popcount(0b0110) => 2

            auto v = std::popcount(
                std::to_underlying(this->mask_) & ~(~static_cast<std::uint64_t>(0b0) << (std::to_underlying(id) + 1))
                );

            assert(v != 0);
            return v - 1;
        }

    public:
        [[nodiscard]] archetype_mask mask() const noexcept
        {
            return this->mask_;
        }

        [[nodiscard]] std::uint32_t archetype_id() const noexcept
        {
            return this->archetype_id_;
        }

    public:
        void debug_print()
        {
            std::print("============================\n");
            for(std::size_t i{}; i < num_entities_; ++i)
            {
                auto chunk = i / allocation_chunk_size_;
                auto pos = i % allocation_chunk_size_;

                std::print("[{} = {}:{}] ", std::to_underlying(entity_ids_[chunk][pos]), chunk, pos);
            }
            std::print("\n");

            for(std::size_t j{}, s{ this->components_.size() }; j < s; ++j)
            {
                component_bump_storage& cmp = this->components_[j];

                for(std::size_t i{}; i < num_entities_; ++i)
                {
                    auto chunk = i / allocation_chunk_size_;
                    auto pos = i % allocation_chunk_size_;

                    std::print("[{} = {}] ", 
                        std::to_underlying(entity_ids_[chunk][pos]), 
                        cmp.type_info->format(get_component_ptr(j, chunk, pos))
                    );
                }

                std::print("\n");
            }
        }
    };
}