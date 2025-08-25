#include <fox/ecs/ecs.hpp>
#include <iostream>

struct comp0_t
{
	comp0_t() = delete;
	comp0_t(const char* str)
		: str(str) {}

	~comp0_t()
	{
		std::cout << "Destroyed0\n";
	}

	std::string str;
};

struct comp1_t
{
	~comp1_t()
	{
		std::cout << "Destroyed1\n";
	}
};

struct comp2_t
{
	~comp2_t()
	{
		std::cout << "Destroyed2\n";
	}
};

int main()
{
	fox::ecs::ecs ecs;

    ecs.component_register<comp0_t>("comp0");
    ecs.component_register<comp1_t>("comp1");
    ecs.component_register<comp2_t>("comp2");

    auto e0 = ecs.entity_create<comp0_t, comp1_t>("", {});

	return 0;
}