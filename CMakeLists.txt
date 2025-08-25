cmake_minimum_required(VERSION 3.20)

project(fox_ecs VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED)

option(FOX_ECS_BUILD_SAMPLES       "If samples are built."     OFF)
option(FOX_ECS_BUILD_TESTS         "If tests are built."       OFF)
option(FOX_ECS_BUILD_BENCHMARKS    "If benchmarks are built."  OFF)

cmake_policy(SET CMP0069 NEW) 
set(CMAKE_POLICY_DEFAULT_CMP0069 NEW)
cmake_policy(SET CMP0135 NEW)
set(CMAKE_POLICY_DEFAULT_CMP0135 NEW)

add_compile_options(-fdiagnostics-color=always)
add_compile_options(-fdiagnostics-show-template-tree)


add_subdirectory("include")

if(FOX_ECS_BUILD_SAMPLES)
    add_subdirectory("sample")
endif()

if(FOX_ECS_BUILD_TESTS)
    add_subdirectory("test")
endif()