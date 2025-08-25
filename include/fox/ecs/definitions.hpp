#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>

namespace fox::ecs
{
    enum class entity_id : std::uint32_t
    {
    };

    static constexpr entity_id invalid_entity_id =
        static_cast<entity_id>(std::numeric_limits<std::underlying_type_t<entity_id>>::max());

    enum class component_id : std::uint8_t
    {
    };

    static constexpr component_id invalid_component_id =
        static_cast<component_id>(std::numeric_limits<std::underlying_type_t<component_id>>::max());

    enum class archetype_mask : std::uint64_t
    {
    };

    class ecs;

    namespace details
    {
        // Template is used here in order not to instantiate the static variable `ids`
        // in case the user provided component ID tracking mechanism is provided.
        template <std::size_t = 0>
        struct component_id_tracker
        {
            static inline std::unordered_map<std::string, std::uint8_t> ids;
        };

        template <class>
        [[nodiscard]] consteval std::string_view type_name()
        {
#if defined(__CLANG__) || defined(__GNUC__) || defined(__PRETTY_FUNCTION__)
            return __PRETTY_FUNCTION__;
#elif defined(_MSC_VER)
            return __FUNCSIG__;
#else
#error "fox::ecs::details::type_name does not support this compiler. Please provide your own implementation."
#endif
        }
    } // namespace details

    namespace customizations
    {
        template <class>
        struct allocation_chunk
        {
            static constexpr std::size_t size = 128;
        };

        template <class T>
        struct component_id
        {
            [[nodiscard]] ::fox::ecs::component_id operator()() const noexcept
            {
                // This will either return existing ID mapping or try to create
                auto& map = details::component_id_tracker<>::ids;
                return static_cast<::fox::ecs::component_id>(
                    map.try_emplace(static_cast<std::string>(details::type_name<T>()), std::size(map)).first->second);
            }
        };
    } // namespace customizations
} // namespace fox::ecs
