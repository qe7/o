cmake_minimum_required(VERSION 3.25)
project(o LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_library(o INTERFACE)
target_include_directories(o INTERFACE include)
target_link_libraries(o INTERFACE Threads::Threads)

enable_testing()
file(GLOB algorithm_headers CONFIGURE_DEPENDS include/o/*_sort.hpp)
foreach(algorithm_header IN LISTS algorithm_headers)
  get_filename_component(algorithm ${algorithm_header} NAME_WE)
  add_executable(test_${algorithm} tests/sorts_correctly.cpp)
  target_link_libraries(test_${algorithm} PRIVATE o)
  target_compile_options(test_${algorithm} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  target_compile_definitions(test_${algorithm} PRIVATE
    ALGORITHM=${algorithm}
    ALGORITHM_HEADER="o/${algorithm}.hpp")
  add_test(NAME ${algorithm} COMMAND test_${algorithm})
  set_tests_properties(${algorithm} PROPERTIES TIMEOUT 120)
endforeach()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/benchmark.cpp)
  add_executable(benchmark benchmarks/benchmark.cpp)
  target_link_libraries(benchmark PRIVATE o)
endif()
