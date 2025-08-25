cmake_minimum_required(VERSION 3.20)

add_library(fox_ecs INTERFACE)
add_library(fox::ecs ALIAS fox_ecs)

target_include_directories(
	fox_ecs
	INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}
)