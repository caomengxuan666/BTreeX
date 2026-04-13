cmake_minimum_required(VERSION 3.20)
project(BTreeX VERSION 1.0.0 LANGUAGES CXX)

# ============================================================================
# Build Configuration
# ============================================================================
# Using CMake Presets (recommended):
#   cmake --preset default
#   cmake --build --preset default
#
# Traditional:
#   cmake -B build -DBUILD_DEV=ON
#   cmake --build build
# ============================================================================

# C++17 Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build options
option(BUILD_DEV "Development mode (Debug + all)" OFF)
option(BUILD_RELEASE_BENCHMARK "Release + benchmark only" OFF)

# Set build type
if(BUILD_DEV)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
    set(ENABLE_TESTS ON)
    set(ENABLE_EXAMPLES ON)
    set(ENABLE_BENCHMARK ON)
elseif(BUILD_RELEASE_BENCHMARK)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
    set(ENABLE_TESTS OFF)
    set(ENABLE_EXAMPLES OFF)
    set(ENABLE_BENCHMARK ON)
else()
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
    set(ENABLE_TESTS OFF)
    set(ENABLE_EXAMPLES OFF)
    set(ENABLE_BENCHMARK OFF)
endif()

# ----------------------------------------------------------------------------
# Library (header-only)
# ----------------------------------------------------------------------------
add_library(btreex INTERFACE)
target_include_directories(btreex INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include>
)

# ----------------------------------------------------------------------------
# Dependencies
# ----------------------------------------------------------------------------
include(FetchContent)

# Google Test
if(ENABLE_TESTS)
    FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

# Google Benchmark
if(ENABLE_BENCHMARK)
    FetchContent_Declare(
            benchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG v1.9.0
    )
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(benchmark)
    
    # Fetch Abseil for comparison benchmarks
    FetchContent_Declare(
        abseil-cpp
        GIT_REPOSITORY https://github.com/abseil/abseil-cpp.git
        GIT_TAG 20240116.2
    )
    set(ABSL_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(ABSL_PROPAGATE_CXX_STD ON CACHE BOOL "" FORCE)
    set(ABSL_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(abseil-cpp)

    # Fetch STX B+ Tree for comparison (true B+ tree implementation)
    FetchContent_Declare(
        stx-btree
        GIT_REPOSITORY https://github.com/bingmann/stx-btree.git
        GIT_TAG master
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(stx-btree)
endif()

# ----------------------------------------------------------------------------
# Build components
# ----------------------------------------------------------------------------
if(ENABLE_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(ENABLE_EXAMPLES)
    add_subdirectory(examples)
endif()

if(ENABLE_BENCHMARK)
    add_subdirectory(benchmark)
endif()
