#include <gtest/gtest.h>
#include <fox/ecs/ecs.hpp>

namespace fox
{
	struct raii_tracker
	{
		std::size_t default_ctr_counter = static_cast<std::size_t>(0);
		std::size_t move_ctr_counter = static_cast<std::size_t>(0);
		std::size_t copy_ctr_counter = static_cast<std::size_t>(0);
		std::size_t dtr_counter = static_cast<std::size_t>(0);
	};

	struct component_base
	{
		raii_tracker* ptr;

		component_base() = delete;

		component_base(raii_tracker* ptr)
			: ptr((assert(ptr), ptr))
		{
			ptr->default_ctr_counter += 1;
		}

		component_base(const component_base& other)
			: ptr(other.ptr)
		{
			ptr->copy_ctr_counter += 1;
		}

		component_base(component_base&& other) noexcept
			: ptr(other.ptr)
		{
			ptr->move_ctr_counter += 1;
		}

		component_base& operator=(const component_base& other) = default;
		component_base& operator=(component_base&& other) noexcept = default;

		~component_base() noexcept
		{
			ptr->dtr_counter += 1;
		}
	};

	struct component_0 : component_base
	{
		using component_base::component_base;
	};

	struct component_1 : component_base
	{
		using component_base::component_base;
	};

	struct component_2 : component_base
	{
		using component_base::component_base;
	};
}