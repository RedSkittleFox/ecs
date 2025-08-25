#include <exception>
#include <gtest/gtest.h>
#include <fox/ecs/details/soa_archetype.hpp>

#include <algorithm>
#include <random>
#include <utility>
#include <vector>
#include <ranges>
#include <unordered_map>

#include "components.hpp"
#include "fox/ecs/definitions.hpp"
#include "owner.hpp"

class soa_archetype_test : public ::testing::Test
{
public:
    using owner_type = owner;
    using proxy_type = owner_proxy;

    using soa_archetype = fox::ecs::details::soa_archetype<owner_type, proxy_type>;

    std::unique_ptr<owner> owner_ptr;

    std::vector<fox::ecs::details::component_type> component_types;

    void SetUp() override
    {
        owner_ptr = std::make_unique<owner>();

        component_types.emplace_back(std::in_place_type<component_0>, "component_0", 16);
        component_types.emplace_back(std::in_place_type<component_1>, "component_1", 16);
        component_types.emplace_back(std::in_place_type<component_2>, "component_2", 16);
    }

    void TearDown() override
    {
        ASSERT_TRUE(owner_ptr->cleared()) << "Memory leak detected.";

        owner_ptr.reset();

        component_types.clear();
    }

    owner* get_owner()
    {
        return owner_ptr.get();
    }

    [[nodiscard]] const fox::ecs::details::component_type* get_component_type(std::size_t idx)
    {
        return std::addressof(component_types[idx]);
    }
};

TEST_F(soa_archetype_test, create_archetype)
{
    soa_archetype v(this->get_owner(), static_cast<fox::ecs::archetype_mask>(0b00111), 0);

    v.setup_component(this->get_owner(), fox::ecs::component_id{0}, this->get_component_type(0));
    v.setup_component(this->get_owner(), fox::ecs::component_id{1}, this->get_component_type(1));
    v.setup_component(this->get_owner(), fox::ecs::component_id{2}, this->get_component_type(2));

    v.clear(this->get_owner());
}

TEST_F(soa_archetype_test, local_component_id)
{
    soa_archetype v(this->get_owner(), static_cast<fox::ecs::archetype_mask>(0b10110), 0);

    v.setup_component(this->get_owner(), fox::ecs::component_id{1}, this->get_component_type(1));
    v.setup_component(this->get_owner(), fox::ecs::component_id{2}, this->get_component_type(2));
    v.setup_component(this->get_owner(), fox::ecs::component_id{4}, this->get_component_type(2));

    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{1}), 0);
    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{2}), 1);
    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{4}), 2);

    v.clear(this->get_owner());
}

TEST_F(soa_archetype_test, create_destroy_entity)
{
    soa_archetype v(this->get_owner(), static_cast<fox::ecs::archetype_mask>(0b10110), 0);

    v.setup_component(this->get_owner(), fox::ecs::component_id{1}, this->get_component_type(1));
    v.setup_component(this->get_owner(), fox::ecs::component_id{2}, this->get_component_type(2));
    v.setup_component(this->get_owner(), fox::ecs::component_id{4}, this->get_component_type(2));

    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{1}), 0);
    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{2}), 1);
    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{4}), 2);

    std::unordered_map<fox::ecs::entity_id, std::uint32_t> global_to_local;
    for ( std::size_t i{}; i < 1024; ++i )
    {
        auto global_id = static_cast<fox::ecs::entity_id>(i);
        global_to_local[global_id] = v.default_construct_entity(this->get_owner(), static_cast<fox::ecs::entity_id>(i));
    }

    // Select random 50 to delete
    auto to_delete = global_to_local
        | std::views::keys
        | std::ranges::to<std::vector>();

    std::mt19937 gen;
    std::ranges::shuffle(to_delete, gen);
    to_delete.resize(std::size(to_delete) / 2);

    for(auto& global : to_delete)
    {
        auto local = global_to_local.at(global);
        global_to_local.erase(global);
        
        auto [global_to_update, new_local] = v.destroy_entity(get_owner(), local);

        if ( global_to_update != fox::ecs::invalid_entity_id )
        {
            ASSERT_TRUE(global_to_local.contains(global_to_update));
            global_to_local.at(global_to_update) = new_local;
        }
    }
    
    v.clear(this->get_owner());
}

TEST_F(soa_archetype_test, transfer_entity)
{
    soa_archetype v(this->get_owner(), static_cast<fox::ecs::archetype_mask>(0b10110), 0);

    v.setup_component(this->get_owner(), fox::ecs::component_id{1}, this->get_component_type(1));
    v.setup_component(this->get_owner(), fox::ecs::component_id{2}, this->get_component_type(2));
    v.setup_component(this->get_owner(), fox::ecs::component_id{4}, this->get_component_type(2));

    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{1}), 0);
    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{2}), 1);
    ASSERT_EQ(v.local_component_id(fox::ecs::component_id{4}), 2);

    std::unordered_map<fox::ecs::entity_id, std::uint32_t> global_to_local;
    for ( std::size_t i{}; i < 1024; ++i )
    {
        auto global_id = static_cast<fox::ecs::entity_id>(i);
        global_to_local[global_id] = v.default_construct_entity(this->get_owner(), static_cast<fox::ecs::entity_id>(i));
    }

    // Select random 50 to delete
    auto to_delete = global_to_local
        | std::views::keys
        | std::ranges::to<std::vector>();

    std::mt19937 gen;
    std::ranges::shuffle(to_delete, gen);
    to_delete.resize(std::size(to_delete) / 2);

    for(auto& global : to_delete)
    {
        auto local = global_to_local.at(global);
        global_to_local.erase(global);
        
        auto [global_to_update, new_local] = v.destroy_entity(get_owner(), local);

        if ( global_to_update != fox::ecs::invalid_entity_id )
        {
            ASSERT_TRUE(global_to_local.contains(global_to_update));
            global_to_local.at(global_to_update) = new_local;
        }
    }
    
    v.clear(this->get_owner());
}
