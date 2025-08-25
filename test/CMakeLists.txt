cmake_minimum_required(VERSION 3.5)
enable_testing()

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.13.0.zip
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(fox_ecs_tests)

target_sources(
    fox_ecs_tests
    PUBLIC
        details/vector_test.cc
        details/dynamic_array_test.cc
        details/hive_test.cc
        details/utilities_test.cc
        details/soa_archetype.cc
        ecs_test.cc
)

target_link_libraries(
    fox_ecs_tests
    GTest::gtest_main
    GTest::gmock_main
    fox_ecs
)

include(GoogleTest)
gtest_discover_tests(fox_ecs_tests)

set_target_properties(gtest_main PROPERTIES FOLDER "vendor")
set_target_properties(gtest PROPERTIES FOLDER "vendor")
set_target_properties(gmock_main PROPERTIES FOLDER "vendor")
set_target_properties(gmock PROPERTIES FOLDER "vendor")