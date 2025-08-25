#pragma once

#include <memory>
#include <utility>
#include <string_view>
#include <typeindex>
#include <type_traits>
#include <format>

#include "fox/ecs/definitions.hpp"

namespace fox::ecs::details
{
	class component_type
	{
		enum class meta_function_mode
		{
			call_default_constructor,
			call_copy_constructor,
			call_move_constructor,
			call_relocate_constructor,
			call_copy_assignment_operator,
			call_move_assignment_operator,
			call_replace_assignment_operator,
			call_destructor,

			range_default_constructor,
			range_copy_constructor,
			range_move_constructor,
			range_relocate_constructor,
			range_copy_assignment_operator,
			range_move_assignment_operator,
			range_replace_assignment_operator,
			range_destructor,

			format,
			get_type_name,
			get_type_id
		};

		void(*meta_function_)(meta_function_mode, void*, void*, std::size_t);
		std::size_t size_;
		std::size_t alignment_;

	    std::string name_;
	    std::size_t chunk_size_;

	public:
		component_type() = delete;
		component_type(const component_type&) = default;
		component_type(component_type&&) noexcept = default;
		component_type& operator=(const component_type&) = default;
		component_type& operator=(component_type&&) noexcept = default;
		~component_type() noexcept = default;

	public:
		template<class T>
		component_type(std::in_place_type_t<T>, std::string name, std::size_t chunk_size)
			: meta_function_(&component_type::meta_function_implementation<T>)
			, size_(sizeof(T))
			, alignment_(alignof(T))
	        , name_(std::move(name))
	        , chunk_size_(chunk_size)
		{}

	private:
		template<class T>
		static void meta_function_implementation(meta_function_mode mode, void* dest, void* src, std::size_t size)
		{
			switch (mode)
			{
			case meta_function_mode::call_default_constructor:
				if constexpr(std::is_default_constructible_v<T>)
				{
					std::construct_at(static_cast<T*>(dest));
					return;
				}
			case meta_function_mode::call_copy_constructor:
			    if constexpr(std::is_copy_constructible_v<T>)
			    {
				    std::construct_at(static_cast<T*>(dest), *static_cast<const T*>(src));
					return;
			    }
			case meta_function_mode::call_move_constructor:
			    if constexpr(std::is_move_constructible_v<T>)
			    {
				    std::construct_at(static_cast<T*>(dest), std::move(*static_cast<T*>(const_cast<void*>(src))));
					return;
			    }
			case meta_function_mode::call_relocate_constructor:
				if constexpr(std::is_move_constructible_v<T>)
				{
					std::construct_at(static_cast<T*>(dest), std::move(*static_cast<T*>(const_cast<void*>(src))));
					std::destroy_at(static_cast<T*>(const_cast<void*>(src)));
					return;
				}
			case meta_function_mode::call_copy_assignment_operator:
			    if constexpr (std::is_copy_assignable_v<T>)
			    {
				    *static_cast<T*>(dest) = *static_cast<const T*>(src);
					return;
			    }
			case meta_function_mode::call_move_assignment_operator:
			    if constexpr(std::is_move_assignable_v<T>)
			    {
				    *static_cast<T*>(dest) = std::move(*static_cast<T*>(const_cast<void*>(src)));
					return;
			    }
			case meta_function_mode::call_replace_assignment_operator:
			    if constexpr(std::is_move_constructible_v<T>)
			    {
			        *static_cast<T*>(dest) = std::move(*static_cast<T*>(src));
					std::destroy_at(static_cast<T*>(const_cast<void*>(src)));
					return;
			    }
			case meta_function_mode::call_destructor:
				if constexpr(std::is_trivially_destructible_v<T> == false)
				{
					std::destroy_at(static_cast<T*>(dest));
					return;
				}
			case meta_function_mode::range_default_constructor:
				if constexpr (std::is_default_constructible_v<T>)
				{
					std::uninitialized_default_construct_n(static_cast<T*>(dest), size);
					return;
				}
			case meta_function_mode::range_copy_constructor:
			    if constexpr(std::is_copy_constructible_v<T>)
			    {
				    std::uninitialized_copy_n(static_cast<const T*>(src), size, static_cast<T*>(dest));
					return;
			    }
			case meta_function_mode::range_move_constructor:
			    if constexpr(std::is_move_constructible_v<T>)
			    {
				    std::uninitialized_move_n(static_cast<T*>(src), size, static_cast<T*>(dest));
					return;
			    }
			case meta_function_mode::range_relocate_constructor:
				if constexpr(std::is_move_constructible_v<T>)
				{
					if constexpr (std::is_trivially_destructible_v<T> == false)
					{
						T* from = static_cast<T*>(const_cast<void*>(src));
						T* to = static_cast<T*>(dest);
						T* to_end = to + size;
						for(; to != to_end; ++to, ++from)
						{
							std::construct_at(to, std::move(*from));
							std::destroy_at(from);
						}
					}
					else
					{
						std::uninitialized_move_n(static_cast<const T*>(src), size, static_cast<T*>(dest));
					}
					return;
				}
			case meta_function_mode::range_copy_assignment_operator:
			    if constexpr(std::is_copy_assignable_v<T>)
			    {
				    std::copy_n(static_cast<const T*>(src), size, static_cast<T*>(dest));
					return;
			    }
			case meta_function_mode::range_move_assignment_operator:
                if constexpr(std::is_move_assignable_v<T>)
			    {
				    T* from = static_cast<T*>(const_cast<void*>(src));
				    T* from_end = from + size;
				    T* to = static_cast<T*>(dest);
			        std::move(from, from_end, to);
					return;
				}
			case meta_function_mode::range_replace_assignment_operator:
			    if constexpr(std::is_move_assignable_v<T>)
			    {
				    T* from = static_cast<T*>(const_cast<void*>(src));
				    T* to = static_cast<T*>(dest);
				    T* to_end = to + size;
				    for (; to != to_end; ++to, ++from)
				    {
					    *to = std::move(*from);
					    if constexpr (std::is_trivially_destructible_v<T> == false)
					    {
						    std::destroy_at(from);
					    }
				    }
					return;
			    }
			case meta_function_mode::range_destructor:
				std::destroy_n(static_cast<T*>(dest), size);
				return;
			case meta_function_mode::format:
			{
				const T* ptr = static_cast<const T*>(dest);
				std::string* to = static_cast<std::string*>(src);

				if constexpr ( std::is_default_constructible_v<std::formatter<T, char>> )
				{
					*to = std::format("{}", *ptr);
				}
				else
				{
					to->reserve(sizeof(T) * 2); // 2 hex chars per byte

					auto it = reinterpret_cast<const std::byte*>(ptr);
					auto end = it + sizeof(T);

					for (; it != end; ++it) {
						*to += std::format("{:02X}", std::to_integer<unsigned>(*it));
					}
				}
				return;
			}
			case meta_function_mode::get_type_name:
				*static_cast<std::string_view*>(dest) = typeid(T).name();
				return;
			case meta_function_mode::get_type_id:
				*static_cast<std::type_index*>(dest) = typeid(T);
				return;
			default:
				std::unreachable();
			}

			assert(!"Unsupported operation on type [T]");
		}

	public:
		void call_default_constructor(void* at) const
		{
			meta_function_(meta_function_mode::call_default_constructor, at, nullptr, {});
		}

		void call_copy_constructor(void* to, const void* from) const
		{
			meta_function_(meta_function_mode::call_copy_constructor, to, const_cast<void*>(from), {});
		}

		void call_move_constructor(void* to, void* from) const
		{
			meta_function_(meta_function_mode::call_move_constructor, to, const_cast<void*>(from), {});
		}

		void call_relocate_constructor(void* to, void* from) const
		{
			meta_function_(meta_function_mode::call_relocate_constructor, to, from, {});
		}

		void call_copy_assignment_operator(void* to, const void* from) const
		{
			meta_function_(meta_function_mode::call_copy_assignment_operator, to, const_cast<void*>(from), {});
		}

		void call_move_assignment_operator(void* to, void* from) const
		{
			meta_function_(meta_function_mode::call_move_assignment_operator, to, from, {});
		}

		void call_replace_assignment_operator(void* to, void* from) const
		{
			meta_function_(meta_function_mode::call_replace_assignment_operator, to, from, {});
		}

		void call_destructor(void* to) const
		{
			meta_function_(meta_function_mode::call_destructor, to, nullptr, {});
		}

	public:
		void range_default_constructor(void* at, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_default_constructor, at, nullptr, count);
		}

		void range_copy_constructor(void* to, const void* from, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_copy_constructor, to, const_cast<void*>(from), count);
		}

		void range_move_constructor(void* to, const void* from, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_move_constructor, to, const_cast<void*>(from), count);
		}

		void range_relocate_constructor(void* to, const void* from, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_relocate_constructor, to, const_cast<void*>(from), count);
		}

		void range_copy_assignment_operator(void* to, const void* from, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_copy_assignment_operator, to, const_cast<void*>(from), count);
		}

		void range_move_assignment_operator(void* to, const void* from, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_move_assignment_operator, to, const_cast<void*>(from), count);
		}

		void range_replace_assignment_operator(void* to, const void* from, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_replace_assignment_operator, to, const_cast<void*>(from), count);
		}

		void range_destructor(void* at, std::size_t count) const
		{
			meta_function_(meta_function_mode::range_destructor, at, nullptr, count);
		}

	public:
		[[nodiscard]] std::string format(void* from) const noexcept
		{
			std::string out;
			meta_function_(meta_function_mode::format, from, std::addressof(out), {});
			return out;
		}

		[[nodiscard]] std::string_view type_name() const noexcept
		{
			std::string_view out;
			meta_function_(meta_function_mode::get_type_name, std::addressof(out), nullptr, {});
			return out;
		}

		[[nodiscard]] std::type_index type_index() const noexcept
		{
			std::type_index out = typeid(void);
			meta_function_(meta_function_mode::get_type_id, std::addressof(out), nullptr, {});
			return out;
		}

		[[nodiscard]] std::size_t size() const noexcept
		{
			return size_;
		}

		[[nodiscard]] std::size_t alignment() const noexcept
		{
			return alignment_;
		}

	    [[nodiscard]] const std::string& name() const noexcept
		{
		    return name_;
		}

		[[nodiscard]] std::size_t chunk_size() const noexcept
		{
			return chunk_size_;
		}
	};
}