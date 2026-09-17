cmake_minimum_required(VERSION 3.16)
project(cchess CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(CCHESS_BUILD_TESTS "Build rule-engine unit tests" ON)

enable_testing()
add_subdirectory(backend)
