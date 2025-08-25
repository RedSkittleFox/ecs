#include <algorithm>
#include <gtest/gtest.h>

#include <fox/ecs/details/hive.hpp>
#include <random>

#include "owner.hpp"

template<class T>
class hive_test;

template<class T, std::size_t ChunkSize, class Owner, class Proxy>
class hive_test<fox::ecs::details::hive<T, ChunkSize, Owner, Proxy>> : public ::testing::Test
{
public:
    using value_type = T;
    using owner_type = Owner;
    using proxy_type = Proxy;

    using hive = fox::ecs::details::hive<T, ChunkSize, Owner, Proxy>;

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
    [[nodiscard]] hive create_sample_hive(owner_type* owner, std::size_t size = 10, size_t seed = 17)
    {
        std::uniform_int_distribution<std::size_t> dist(0, 100);
        std::mt19937 rng(seed);

        hive from;

        std::vector<std::size_t> indices;

        for ( std::size_t i{}; i < size * 2; ++i)
            indices.push_back(from.emplace(owner, dist(rng)));

        std::ranges::shuffle(indices, rng);

        for (std::size_t i{}; i < size; ++i)
        {
            from.erase(owner, indices[i]);
        }

        return from;
    }

    void expect_empty(const hive& v)
    {
        ASSERT_EQ(v.size(), 0);
        ASSERT_EQ(v.capacity(), 0);
    }

    void expect_equal(const hive& lhs, const hive& rhs)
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
        fox::ecs::details::hive<uint32_t, 32, owner, owner_proxy>,
        fox::ecs::details::hive<uint32_t, 128, owner, owner_proxy>
    >;
}


TYPED_TEST_SUITE(hive_test, test_types);

TYPED_TEST(hive_test, default_constructor)
{
    using hive = TestFixture::hive;
    hive v;
    this->expect_empty(v);
}

TYPED_TEST(hive_test, copy_constructor)
{
    using hive = TestFixture::hive;
    
    auto from = this->create_sample_hive(this->get_owner());
    hive to(this->get_owner(), from);

    this->expect_equal(from, to);

    from.clear(this->get_owner());
    to.clear(this->get_owner());
}

TYPED_TEST(hive_test, move_constructor)
{
    using hive = TestFixture::hive;
    
    auto from = this->create_sample_hive(this->get_owner());
    auto from2 = this->create_sample_hive(this->get_owner());
    hive to(std::move(from));

    this->expect_empty(from);
    this->expect_equal(from2, to);

    from.clear(this->get_owner());
    from2.clear(this->get_owner());
    to.clear(this->get_owner());
}

// Assignment operator (copy)
TYPED_TEST(hive_test, copy_assignment)
{
    using hive = TestFixture::hive;

    auto from = this->create_sample_hive(this->get_owner());
    auto to = this->create_sample_hive(this->get_owner(), 32);
    to.copy_from(this->get_owner(), from);

    this->expect_equal(from, to);

    from.clear(this->get_owner());
    to.clear(this->get_owner());
}

// Assignment operator (move)
TYPED_TEST(hive_test, move_assignment)
{
    using hive = TestFixture::hive;

    auto from = this->create_sample_hive(this->get_owner());
    auto from2 = this->create_sample_hive(this->get_owner());
    auto to = this->create_sample_hive(this->get_owner(), 32);
    to.move_from(this->get_owner(), std::move(from));

    this->expect_empty(from);
    this->expect_equal(from2, to);

    from2.clear(this->get_owner());
    to.clear(this->get_owner());
}

TYPED_TEST(hive_test, emplace_and_erase)
{
    using hive = TestFixture::hive;

    hive v;
    auto* owner = this->get_owner();

    // Emplace several elements
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < 8; ++i)
        indices.push_back(v.emplace(owner, i * 10));

    EXPECT_EQ(v.size(), 8);

    // Check values
    for (std::size_t i = 0; i < indices.size(); ++i)
        EXPECT_EQ(v[indices[i]], i * 10);

    // Erase a few elements
    v.erase(owner, indices[2]);
    v.erase(owner, indices[5]);
    EXPECT_EQ(v.size(), 6);

    // Remaining elements are correct
    for (std::size_t i = 0; i < indices.size(); ++i)
    {
        if (i == 2 || i == 5) continue;
        EXPECT_EQ(v[indices[i]], i * 10);
    }

    v.clear(owner);
    this->expect_empty(v);
}

// clear
TYPED_TEST(hive_test, clear)
{
    using hive = TestFixture::hive;

    auto v = this->create_sample_hive(this->get_owner());
    v.clear(this->get_owner());

    this->expect_empty(v);
}

// operator[]
TYPED_TEST(hive_test, element_access)
{
    using hive = TestFixture::hive;

    auto* owner = this->get_owner();
    hive v;
    std::vector<std::size_t> indices;
    std::vector<typename TestFixture::value_type> expected;

    // Emplace known values
    for (size_t i = 0; i < 10; ++i) {
        indices.push_back(v.emplace(owner, static_cast<typename TestFixture::value_type>(i * 3)));
        expected.push_back(static_cast<typename TestFixture::value_type>(i * 3));
    }

    // Check that elements are accessible and match expected values
    for (size_t i = 0; i < indices.size(); ++i)
        EXPECT_EQ(v[indices[i]], expected[i]);

    v.clear(owner);
}