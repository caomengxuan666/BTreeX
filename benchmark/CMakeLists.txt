# BTreeX Benchmarks

# Basic BTreeX benchmark
add_executable(btree_x_benchmark basic_benchmark.cpp)
target_link_libraries(btree_x_benchmark PRIVATE benchmark::benchmark benchmark::benchmark_main btreex)

# Compiler options for benchmarks
if(MSVC)
    target_compile_options(btree_x_benchmark PRIVATE /permissive-)
endif()

# ============================================================================
# External B+ Tree Implementations for Comparison
# ============================================================================

# 1. Abseil B+ Tree (Google's implementation)
add_executable(absl_btree_benchmark absl_btree_benchmark.cpp)
target_link_libraries(absl_btree_benchmark PRIVATE benchmark::benchmark benchmark::benchmark_main absl::flat_hash_map)
target_include_directories(absl_btree_benchmark PRIVATE ${absl_SOURCE_DIR})
if(MSVC)
    target_compile_options(absl_btree_benchmark PRIVATE /permissive-)
endif()

# 2. Comparison benchmark (run all implementations side by side)
add_executable(comparison_benchmark comparison_benchmark.cpp)
target_link_libraries(comparison_benchmark PRIVATE benchmark::benchmark benchmark::benchmark_main btreex absl::flat_hash_map)
target_include_directories(comparison_benchmark PRIVATE 
    ${absl_SOURCE_DIR}
    ${stx-btree_SOURCE_DIR}/include
)
if(MSVC)
    target_compile_options(comparison_benchmark PRIVATE /permissive-)
endif()

# ============================================================================
# Additional Implementations (Optional - Uncomment to enable)
# ============================================================================

# 3. libpmemobj-cpp B+ Tree (Persistent memory B+ tree)
# Note: Requires PMDK installation
# add_executable(pmemobj_btree_benchmark pmemobj_btree_benchmark.cpp)
# target_link_libraries(pmemobj_btree_benchmark PRIVATE benchmark::benchmark benchmark::benchmark_main pmemobj++ pmemobj)
# if(MSVC)
#     target_compile_options(pmemobj_btree_benchmark PRIVATE /permissive-)
# endif()