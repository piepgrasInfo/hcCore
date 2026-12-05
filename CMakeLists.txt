# hcCore with CMake: the static library `hcCore` and, unless HCCORE_TESTS is off, one ctest per GoogleTest case.
#
#   cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
#
# The Makefile build (make check, make check-asan) is unchanged and stays the reference. A project that takes hcCore
# as a subtree adds it with add_subdirectory(extern/hcCore) and links `hcCore`; the include paths are hyperpac's
# ("engine/hcTools.h"), as with the Makefile's -I.

cmake_minimum_required(VERSION 3.28)
project(hcCore VERSION 1.2.1 LANGUAGES CXX)
# hcCore has no C++ modules: without the scan for them a clang that lacks clang-scan-deps builds it too
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(HCCORE_TESTS "build hcCore's tests and register them with ctest" ON)

add_library(hcCore STATIC
	engine/hcTools.cpp
	engine/hcTime.cpp
	engine/math/hcGraph.cpp
	engine/hcCSP.cpp
	engine/hcSink.cpp
)
target_include_directories(hcCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(hcCore PUBLIC cxx_std_20)
target_compile_definitions(hcCore PUBLIC hcFloat=double)
target_compile_options(hcCore PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(hcCore PROPERTIES CXX_EXTENSIONS OFF)

if(HCCORE_TESTS)
	enable_testing()
	if(NOT TARGET GTest::gtest_main)
		find_package(GTest 1.14 REQUIRED)
	endif()
	include(GoogleTest)

	# the tests run from a directory of their own, as the Makefile's run from bin/
	set(HCCORE_TEST_DIR ${CMAKE_CURRENT_BINARY_DIR}/test-run)
	file(MAKE_DIRECTORY ${HCCORE_TEST_DIR})

	file(GLOB HCCORE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp)
	foreach(source IN LISTS HCCORE_TEST_SOURCES)
		get_filename_component(name ${source} NAME_WE)
		add_executable(hcCore_${name} ${source})
		target_link_libraries(hcCore_${name} PRIVATE hcCore GTest::gtest_main)
		target_compile_options(hcCore_${name} PRIVATE -Wall -Wextra -Wpedantic
			# the value-semantics tests assign objects to themselves on purpose
			$<$<CXX_COMPILER_ID:Clang>:-Wno-self-assign-overloaded>)
		set_target_properties(hcCore_${name} PROPERTIES CXX_EXTENSIONS OFF)
		gtest_discover_tests(hcCore_${name}
			TEST_PREFIX "hcCore."
			WORKING_DIRECTORY ${HCCORE_TEST_DIR}
			DISCOVERY_MODE PRE_TEST
		)
	endforeach()
endif()
