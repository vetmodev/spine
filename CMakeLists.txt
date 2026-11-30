cmake_minimum_required(VERSION 3.20)
project(spine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(spine INTERFACE)
target_include_directories(spine INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

enable_testing()

add_executable(spine_tests tests/test_spsc_queue.cpp)
target_link_libraries(spine_tests PRIVATE spine)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(spine_tests PRIVATE -Wall -Wextra -Werror -pedantic)
endif()

add_test(NAME spsc_queue COMMAND spine_tests)
