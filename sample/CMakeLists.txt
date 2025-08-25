cmake_minimum_required(VERSION 3.5)

add_executable(fox_ecs_sample)

target_sources(
    fox_ecs_sample
    PUBLIC
        main.cpp
)

target_link_libraries(
    fox_ecs_sample
    fox_ecs
)
