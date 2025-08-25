#include <gtest/gtest.h>

#include <fox/ecs/details/dynamic_array.hpp>
#include <random>

#include "owner.hpp"

template<class T>
class dynamic_array_test;

template<class T, class Owner, class Proxy>
class dynamic_array_test<fox::ecs::details::dynamic_array<T, Owner, Proxy>> : public ::testing::Test
{
public:
    using value_type = T;
    using owner_type = Owner;
    using proxy_type = Proxy;

    using dynamic_array = fox::ecs::details::dynamic_array<T, Owner, Proxy>;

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
    [[nodiscard]] dynamic_array create_sample_dynamic_array(owner_type* owner, std::size_t size = 10, size_t seed = 17)
    {
        std::uniform_int_distribution<std::size_t> dist(0, 100);
        std::mt19937 rng(seed);

        dynamic_array from;
        for ( std::size_t i{}; i < size; ++i)
            from.push_back(owner, dist(rng));

        return from;
    }

    void expect_empty(const dynamic_array& v)
    {
        ASSERT_EQ(v.size(), 0);
        ASSERT_EQ(v.capacity(), 0);
    }

    void expect_equal(const dynamic_array& lhs, const dynamic_array& rhs)
    {
        ASSERT_EQ(lhs.size(), rhs.size());
        ASSERT_EQ(lhs.capacity(), rhs.capacity());

        for ( std::size_t i{}; i < lhs.size(); ++i)
        {
            EXPECT_EQ(lhs.operator[](i), rhs.operator[](i));
        }
    }
};

namespace
{
    using test_types = ::testing::Types<
        fox::ecs::details::dynamic_array<uint32_t, owner, owner_proxy>
    >;
}


TYPED_TEST_SUITE(dynamic_array_test, test_types);

TYPED_TEST(dynamic_array_test, default_constructor)
{
    using dynamic_array = TestFixture::dynamic_array;
    dynamic_array v;
    this->expect_empty(v);
}

TYPED_TEST(dynamic_array_test, copy_constructor)
{
    using dynamic_array = TestFixture::dynamic_array;
    
    auto from = this->create_sample_dynamic_array(this->get_owner());
    dynamic_array to(this->get_owner(), from);

    this->expect_equal(from, to);

    from.clear(this->get_owner());
    to.clear(this->get_owner());
}

TYPED_TEST(dynamic_array_test, move_constructor)
{
    using dynamic_array = TestFixture::dynamic_array;
    
    auto from = this->create_sample_dynamic_array(this->get_owner());
    auto from2 = this->create_sample_dynamic_array(this->get_owner());
    dynamic_array to(std::move(from));

    this->expect_empty(from);
    this->expect_equal(from2, to);

    from.clear(this->get_owner());
    from2.clear(this->get_owner());
    to.clear(this->get_owner());
}

// Assignment operator (copy)
TYPED_TEST(dynamic_array_test, copy_assignment)
{
    using dynamic_array = TestFixture::dynamic_array;

    auto from = this->create_sample_dynamic_array(this->get_owner());
    auto to = this->create_sample_dynamic_array(this->get_owner(), 32);
    to.copy_from(this->get_owner(), from);

    this->expect_equal(from, to);

    from.clear(this->get_owner());
    to.clear(this->get_owner());
}

// Assignment operator (move)
TYPED_TEST(dynamic_array_test, move_assignment)
{
    using dynamic_array = TestFixture::dynamic_array;

    auto from = this->create_sample_dynamic_array(this->get_owner());
    auto from2 = this->create_sample_dynamic_array(this->get_owner());
    auto to = this->create_sample_dynamic_array(this->get_owner(), 32);
    to.move_from(this->get_owner(), std::move(from));

    this->expect_empty(from);
    this->expect_equal(from2, to);

    from2.clear(this->get_owner());
    to.clear(this->get_owner());
}

// push_back and pop_back
TYPED_TEST(dynamic_array_test, push_and_pop_back)
{
    using dynamic_array = TestFixture::dynamic_array;

    dynamic_array v;
    for (size_t i = 0; i < 100; ++i)
        v.push_back(this->get_owner(), i);

    EXPECT_EQ(v.size(), 100);

    for (size_t i = 0; i < 100; ++i)
        EXPECT_EQ(v[i], i);

    for (size_t i = 0; i < 100; ++i)
        v.pop_back(this->get_owner());

    this->expect_empty(v);

    v.clear(this->get_owner());
}

// clear
TYPED_TEST(dynamic_array_test, clear)
{
    using dynamic_array = TestFixture::dynamic_array;

    auto v = this->create_sample_dynamic_array(this->get_owner());
    v.clear(this->get_owner());

    this->expect_empty(v);
}

// operator[]
TYPED_TEST(dynamic_array_test, element_access)
{
    using dynamic_array = TestFixture::dynamic_array;

    auto v = this->create_sample_dynamic_array(this->get_owner());

    for (size_t i = 0; i < v.size(); ++i)
        v[i] = i;

    for (size_t i = 0; i < v.size(); ++i)
        EXPECT_EQ(v[i], i);

    v.clear(this->get_owner());
}