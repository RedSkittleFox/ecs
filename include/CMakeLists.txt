cmake_minimum_required(VERSION 3.20)

file(GLOB_RECURSE SOURCES
	"${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.h"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.hpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.c"
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES})

add_library(
	fox_ecs
	INTERFACE
	${SOURCES}
)

add_library(
	fox::ecs
	ALIAS
	fox_ecs
)

target_include_directories(
	fox_ecs
	INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}
)