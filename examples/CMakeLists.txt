# BTreeX Examples
# Add example executables here when they are created

# Basic example covering all APIs
add_executable(btree_x_example basic_example.cpp)
target_link_libraries(btree_x_example PRIVATE btreex)

# Compiler options for this target only
if (MSVC)
    target_compile_options(btree_x_example PRIVATE /W4 /permissive-)
    target_compile_definitions(btree_x_example PRIVATE _CRT_SECURE_NO_WARNINGS)
else ()
    target_compile_options(btree_x_example PRIVATE -Wall -Wextra)
endif ()
