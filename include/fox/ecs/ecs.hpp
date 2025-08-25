#pragma once

#include <cassert>
#include <memory>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <format>
#include <bit>
#include <type_traits>


#include <fox/ecs/definitions.hpp>
#include <fox/ecs/details/dynamic_array.hpp>
#include <fox/ecs/details/vector.hpp>
#include <fox/ecs/details/hive.hpp>
#include <fox/ecs/details/component_type.hpp>
#include <fox/ecs/details/soa_archetype.hpp>

namespace fox::ecs
{
    class ecs
    {
        struct allocator_proxy
        {
            static void* allocate(ecs* owner, std::size_t size, std::size_t alignment)
            {
                return owner->allocate(size, alignment);
            }

            static void deallocate(ecs* owner, void* ptr, std::size_t size, std::size_t alignment)
            {
                return owner->deallocate(ptr, size, alignment);
            }
        };

    private:
        template<class T> using vector = details::vector<T, ecs, allocator_proxy>;
        template<class T> using dynamic_array = details::dynamic_array<T, ecs, allocator_proxy>;
        template<class T, std::size_t ChunkSize> using hive = details::hive<T, ChunkSize, ecs, allocator_proxy>;
        template<class T> using unique_ptr = details::unique_ptr<T, ecs, allocator_proxy>;
        using soa_archetype = details::soa_archetype<ecs, allocator_proxy>;

        template<class T> using component_id_functor = customizations::component_id<T>;
        template<class T> using allocation_chunk_functor = customizations::allocation_chunk<T>;

    private:
        vector<unique_ptr<details::component_type>> component_types_;
        vector<unique_ptr<soa_archetype>> soa_archetypes_;

        // archetypes containing only one type, used to kickstart a directed search
        std::vector<soa_archetype*> primary_soa_archetypes_;

        struct entity_location
        {
            std::uint32_t archetype_id;
            std::uint32_t local_entity_id;
        };

        hive<entity_location, 128> global_to_local_entity_locations_;

    private:
        template<class... Args>
        void debug_assert(bool b, std::format_string<Args...> fmt, Args&&... args)
        {
            assert(b);
        }

        template<class... Args>
        void release_assert(bool b, std::format_string<Args...> fmt, Args&&... args)
        {
            assert(b);
        }

    private:
        void* allocate(std::size_t size, std::size_t alignment)
        {
            return std::aligned_alloc(alignment, size);
        }

        void deallocate(void* pointer, std::size_t size, std::size_t alignment)
        {
            return std::free(pointer);
        }

    private:
        template<class... Components>
        [[nodiscard]] archetype_mask archetype_mask_from_types() const noexcept
        {
            std::underlying_type_t<archetype_mask> mask = 0b0;

            mask = ((0b1 << std::to_underlying(customizations::component_id<Components>{}())) || ... );

            return static_cast<archetype_mask>(mask);
        }

        [[nodiscard]] soa_archetype* get_soa_archetype(archetype_mask mask)
        {
            // TODO: Climb the archetype tree instead

            // Check if archetype exists by doing a search, insert into array otherwise
            for (std::size_t i{}; i < std::size(this->soa_archetypes_); ++i)
            {
                auto ptr = this->soa_archetypes_[i].get();
                if (static_cast<archetype_mask>(ptr->mask()) == mask )
                    return ptr;
            }

            std::uint32_t archetype_id = std::size(this->soa_archetypes_);
            return this->soa_archetypes_.emplace_back(this, std::in_place, mask, archetype_id).get();
        }

        [[nodiscard]] entity_id global_entity_allocate_id()
        {
            return static_cast<entity_id>(this->global_to_local_entity_locations_.emplace(this));
        }

        void global_entity_deallocate_id(entity_id id)
        {
            this->global_to_local_entity_locations_.erase(this, std::to_underlying(id));
        }

    public:
        template<class T>
        archetype_mask component_register(std::string_view name)
        {
            // Get the component ID
            auto id = std::to_underlying(customizations::component_id<T>{}());

            // Assert if the ID/Component hasn't been registered yet
            this->release_assert(std::size(this->component_types_) <= id || this->component_types_[id].get() == nullptr,
                "TODO:");

            // Allocate enough space
            if ( id >= std::size(this->component_types_) )
            {
                this->component_types_.resize(this, id + 1);
            }

            // Add the component to the array
            this->component_types_[id].move_from(this, unique_ptr<details::component_type>(
                this,
                std::in_place,
                std::in_place_type<T>,
                static_cast<std::string>(name),
                allocation_chunk_functor<T>::size
                ));

            return static_cast<archetype_mask>(0b1 << id);
        }

        template<class T>
        void component_unregister()
        {
            this->component_unregister(this->component_get_mask<T>());
        }

        void component_unregister(std::string_view name)
        {
            for (std::size_t i{}; i < std::size(this->component_types_); ++i)
            {
                if ( this->component_types_[i].get() == nullptr )
                    continue;

                if (this->component_types_[i]->name() != name)
                    continue;

                this->component_unregister(static_cast<archetype_mask>(0b1 << i));
                return;
            }

            this->release_assert(
                false,
                "Component with the name '{}' doesn't exist.", name
            );
        }

        void component_unregister(archetype_mask mask)
        {
            std::size_t id = std::countr_zero(std::to_underlying(mask));

            this->release_assert(
                id < std::size(this->component_types_) &&
                this->component_types_[id].get() != nullptr,
                "Component with id '{}' has not been registered.", id
            );

            this->component_types_[id].clear(this);
        }

        template<class T>
        [[nodiscard]] archetype_mask component_get_mask() const
        {
            auto id = customizations::component_id<T>{}();
            return static_cast<archetype_mask>(0b1 << id);
        }

    public:
        entity_id entity_create(archetype_mask mask)
        {
            auto archetype = this->get_soa_archetype(mask);

            auto global_entity_id = this->global_entity_allocate_id();
            auto local_entity_id = archetype->default_construct_entity(this, global_entity_id);

            auto& loc = global_to_local_entity_locations_[std::to_underlying(global_entity_id)];
            loc.archetype_id = archetype->archetype_id();
            loc.local_entity_id = local_entity_id;

            return global_entity_id;
        }

        template<class... Components>
        std::tuple<entity_id, Components*...> entity_create()
            requires (std::is_default_constructible_v<Components> && ...)
        {
            auto archetype_mask = archetype_mask_from_types<Components...>();
            auto [archetype_id, archetype] = this->get_soa_archetype(archetype_mask);

            auto global_entity_id = this->global_entity_allocate_id();
            auto local_entity_id = archetype->create_entity(global_entity_id);

            auto& loc = global_to_local_entity_locations_[std::to_underlying(global_entity_id)];
            loc.archetype_id = archetype_id;
            loc.local_entity_id = local_entity_id;

            auto construct_component = [&]<class T>() -> T*
                {
                    void* p_component = archetype->get(archetype->template local_component_id<T>(), local_entity_id);
                    return std::construct_at(static_cast<T*>(p_component));
                };

            return std::tuple<entity_id, Components*...>{ global_entity_id, construct_component.template operator()<Components>()... };
        }

        template<class... Components>
        entity_id entity_create(Components&&... components)
        {
            auto archetype_mask = this->archetype_mask_from_types<Components...>();
            auto archetype = this->get_soa_archetype(archetype_mask);

            auto global_entity_id = this->global_entity_allocate_id();
            auto consturcted_entity = archetype->template manually_construct_entity<std::remove_cvref_t<Components>...>(this, global_entity_id,
                { customizations::component_id<std::remove_cvref_t<Components>>{}()... }
            );

            auto& loc = global_to_local_entity_locations_[std::to_underlying(global_entity_id)];
            loc.archetype_id = archetype->archetype_id();
            loc.local_entity_id = std::get<0>(consturcted_entity);

            ( std::construct_at(std::get<std::remove_cvref_t<Components>*>(consturcted_entity), std::forward<Components>(components)), ... );

            return global_entity_id;
        }

        void entity_destroy(entity_id id)
        {
            auto [archetype_id, local_entity_id] = global_to_local_entity_locations_[std::to_underlying(id)];
            soa_archetype* archetype = soa_archetypes_[archetype_id].get();

            auto [global_id_to_update, updated_local_location] = archetype->destroy_entity(this, local_entity_id);

            if ( global_id_to_update != invalid_entity_id)
            {
                global_to_local_entity_locations_[ std::to_underlying(global_id_to_update) ].local_entity_id = updated_local_location;
            }
        }

        template<class Component, class... Args>
        Component* entity_add_component(Args&&...) requires(std::constructible_from<Component, Args...>);

        template<class... Components>
        std::tuple<Components*...> entity_add_components() requires (std::is_default_constructible_v<Components> && ...);

        template<class... Components>
        std::tuple<Components*...> entity_add_components(Components&&... components);

        void entity_add_components(archetype_mask mask);

        template<class... Components>
        void entity_remove_components();

        void entity_remove_components(archetype_mask mask);

        template<class... Components>
        [[nodiscard]] std::tuple<Components*...> entity_get_components(entity_id id);

        template<class Component>
        [[nodiscard]] Component* entity_get_component(entity_id id);

        void entity_get_components(entity_id id, archetype_mask mask, void** out_component_pointers);

        [[nodiscard]] void* entity_get_component(entity_id id, archetype_mask mask);
    public:

    };
}
