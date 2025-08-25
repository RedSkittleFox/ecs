#include <gtest/gtest.h>

#include <fox/ecs/details/unique_ptr.hpp>
#include <random>

#include "owner.hpp"

template<class T>
class unique_ptr_test;

template<class T, class Owner, class Proxy>
class unique_ptr_test<fox::ecs::details::unique_ptr<T, Owner, Proxy>> : public ::testing::Test
{
public:
    using value_type = T;
    using owner_type = Owner;
    using proxy_type = Proxy;

    using unique_ptr = fox::ecs::details::unique_ptr<T, Owner, Proxy>;

    std::unique_ptr<owner> owner_ptr;

    void SetUp() override
    {
        owner_ptr = std::make_unique<owner>();
    }

    void TearDown() override
    {
        ASSERT_TRUE(owner_ptr->cleared())
            << "Memory leak detected.";
        owner_ptr.reset();
    }

    owner* get_owner()
    {
        return owner_ptr.get();
    }

public:
};

namespace
{
    using test_types = ::testing::Types<
        fox::ecs::details::unique_ptr<uint32_t, owner, owner_proxy>
    >;
}


TYPED_TEST_SUITE(unique_ptr_test, test_types);

TYPED_TEST(unique_ptr_test, default_constructor)
{
    using unique_ptr = TestFixture::unique_ptr;
    unique_ptr v;
    ASSERT_EQ(v.get(), nullptr);
}

TYPED_TEST(unique_ptr_test, in_place_construct)
{
    using unique_ptr = TestFixture::unique_ptr;
    unique_ptr v(this->get_owner(), std::in_place, 42);
    ASSERT_NE(v.get(), nullptr);
    ASSERT_EQ(*v, 42);
    v.clear(this->get_owner());
    ASSERT_EQ(v.get(), nullptr);
}

TYPED_TEST(unique_ptr_test, move_construct)
{
    using unique_ptr = TestFixture::unique_ptr;
    unique_ptr v(this->get_owner(), std::in_place, 42);
    unique_ptr u(std::move(v));
    ASSERT_NE(u.get(), nullptr);
    ASSERT_EQ(v.get(), nullptr);
    ASSERT_EQ(*u, 42);
    u.clear(this->get_owner());
    ASSERT_EQ(u.get(), nullptr);
}

TYPED_TEST(unique_ptr_test, move_from)
{
    using unique_ptr = TestFixture::unique_ptr;
    unique_ptr v(this->get_owner(), std::in_place, 42);
    unique_ptr u(this->get_owner(), std::in_place, 17);
    u.move_from(this->get_owner(), std::move(v));
    ASSERT_NE(u.get(), nullptr);
    ASSERT_EQ(v.get(), nullptr);
    ASSERT_EQ(*u, 42);
    u.clear(this->get_owner());
    ASSERT_EQ(u.get(), nullptr);
}