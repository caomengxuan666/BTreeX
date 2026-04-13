# BTreeX Tests

# Basic test
add_executable(btree_x_test basic_test.cpp)
target_link_libraries(btree_x_test PRIVATE GTest::gtest GTest::gtest_main btreex)

# Compiler options for tests
if (MSVC)
    target_compile_options(btree_x_test PRIVATE /permissive-)
endif ()

add_test(NAME basic_test COMMAND btree_x_test)
