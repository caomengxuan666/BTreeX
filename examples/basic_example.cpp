// BTreeX Example - covering all API usages
#include "../BTreeX/btree_x.hpp"
#include <iostream>
#include <vector>
#include <cassert>
#include<string>

using namespace btreex;

void print_separator(const std::string &title) {
    std::cout << "\n========== " << title << " ==========\n";
}

void test_basic_operations() {
    print_separator("Basic Operations");

    BTreeX<int> tree;

    // 1. Insert - insert elements
    std::cout << "Inserting elements: 10, 20, 15, 30, 25\n";
    assert(tree.Insert(10) == true);
    assert(tree.Insert(20) == true);
    assert(tree.Insert(15) == true);
    assert(tree.Insert(30) == true);
    assert(tree.Insert(25) == true);

    // 2. Contains - check if element exists
    std::cout << "Contains(15): " << (tree.Contains(15) ? "true" : "false") << "\n";
    std::cout << "Contains(100): " << (tree.Contains(100) ? "true" : "false") << "\n";

    // 3. Empty - check if tree is empty
    std::cout << "Is tree empty: " << (tree.Empty() ? "true" : "false") << "\n";

    // 4. Size - number of elements
    std::cout << "Tree size: " << tree.Size() << "\n";

    // 5. Height - tree height
    std::cout << "Tree height: " << tree.Height() << "\n";

    // 6. NodeCount - number of nodes
    std::cout << "Node count: " << tree.NodeCount() << "\n";
}

void test_insert_duplicate() {
    print_separator("Insert Duplicate Elements");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(20);

    bool result = tree.Insert(10); // Insert duplicate
    std::cout << "Try to insert duplicate element 10: " << (result ? "success" : "failed (correct)") << "\n";
    assert(result == false);
    assert(tree.Size() == 2);
}

void test_delete() {
    print_separator("Delete Operations");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(20);
    tree.Insert(15);
    tree.Insert(30);

    std::cout << "Size before delete: " << tree.Size() << "\n";
    bool deleted = tree.Delete(15);
    std::cout << "Delete element 15: " << (deleted ? "success" : "failed") << "\n";
    std::cout << "Size after delete: " << tree.Size() << "\n";
    std::cout << "Contains(15): " << (tree.Contains(15) ? "true" : "false (correct)") << "\n";

    // Delete non-existent element
    deleted = tree.Delete(100);
    std::cout << "Delete non-existent element 100: " << (deleted ? "success" : "failed (correct)") << "\n";
}

void test_rank_operations() {
    print_separator("Rank Operations");

    BTreeX<int> tree;
    tree.Insert(30);
    tree.Insert(10);
    tree.Insert(50);
    tree.Insert(20);
    tree.Insert(40);

    // GetRank - get rank of element (0-based)
    auto rank = tree.GetRank(20);
    if (rank.has_value()) {
        std::cout << "Rank of element 20: " << rank.value() << "\n";
    }

    // Reverse rank
    auto reverse_rank = tree.GetRank(20, true);
    if (reverse_rank.has_value()) {
        std::cout << "Reverse rank of element 20: " << reverse_rank.value() << "\n";
    }

    // Get rank of non-existent element
    auto nonexist_rank = tree.GetRank(100);
    std::cout << "Rank of element 100: " << (nonexist_rank.has_value()
                                                 ? std::to_string(nonexist_rank.value())
                                                 : "none (correct)") << "\n";
}

void test_iteration() {
    print_separator("Iteration Operations");

    BTreeX<int> tree;
    std::vector<int> values = {10, 30, 20, 50, 40, 60};
    for (int v: values) {
        tree.Insert(v);
    }

    std::cout << "Forward iteration (rank 1 to 3):\n";
    tree.Iterate(1, 3, [](int item) {
        std::cout << "  " << item << "\n";
        return true;
    });

    std::cout << "Reverse iteration (rank 1 to 3):\n";
    tree.IterateReverse(1, 3, [](int item) {
        std::cout << "  " << item << "\n";
        return true;
    });
}

void test_range_queries() {
    print_separator("Range Queries");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(30);
    tree.Insert(20);
    tree.Insert(50);
    tree.Insert(40);

    // GEQ - greater than or equal query
    auto path_geq = tree.GEQ(25);
    if (!path_geq.Empty()) {
        std::cout << "GEQ(25) found first element: " << path_geq.Terminal() << "\n";
    } else {
        std::cout << "GEQ(25) no element found\n";
    }

    // LEQ - less than or equal query
    auto path_leq = tree.LEQ(25);
    if (!path_leq.Empty()) {
        std::cout << "LEQ(25) found max element: " << path_leq.Terminal() << "\n";
    } else {
        std::cout << "LEQ(25) no element found\n";
    }
}

void test_from_rank() {
    print_separator("Get Element From Rank");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(30);
    tree.Insert(20);
    tree.Insert(50);
    tree.Insert(40);

    for (uint32_t i = 0; i < tree.Size(); ++i) {
        auto path = tree.FromRank(i);
        std::cout << "Rank " << i << ": " << path.Terminal() << "\n";
    }
}

void test_clear() {
    print_separator("Clear Tree");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(20);
    tree.Insert(30);

    std::cout << "Before clear - Size: " << tree.Size() << ", NodeCount: " << tree.NodeCount() << "\n";

    tree.Clear();

    std::cout << "After clear - Size: " << tree.Size() << ", NodeCount: " << tree.NodeCount() << "\n";
    std::cout << "Empty: " << (tree.Empty() ? "true (correct)" : "false") << "\n";
}

void test_force_update() {
    print_separator("Force Update");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(20);
    tree.Insert(30);

    std::cout << "Elements before update: ";
    tree.Iterate(0, static_cast<uint32_t>(tree.Size() - 1), [](int item) {
        std::cout << item << " ";
        return true;
    });
    std::cout << "\n";

    // Force update 20 to 25
    tree.ForceUpdate(20, 25);

    std::cout << "Elements after update: ";
    tree.Iterate(0, static_cast<uint32_t>(tree.Size() - 1), [](int item) {
        std::cout << item << " ";
        return true;
    });
    std::cout << "\n";
}

void test_delete_by_path() {
    print_separator("Delete By Path");

    BTreeX<int> tree;
    tree.Insert(10);
    tree.Insert(20);
    tree.Insert(30);
    tree.Insert(40);

    std::cout << "Size before delete: " << tree.Size() << "\n";

    // Get element by path and delete
    auto path = tree.GEQ(25); // find 30
    if (!path.Empty()) {
        std::cout << "Found element: " << path.Terminal() << "\n";
        tree.Delete(path);
    }

    std::cout << "Size after delete: " << tree.Size() << "\n";
    std::cout << "Current elements: ";
    tree.Iterate(0, static_cast<uint32_t>(tree.Size() - 1), [](int item) {
        std::cout << item << " ";
        return true;
    });
    std::cout << "\n";
}

void test_custom_policy() {
    print_separator("Custom Policy");

    // BTreeX with default policy
    BTreeX<int, BTreeXPolicy<int> > tree;

    tree.Insert(100);
    tree.Insert(200);
    tree.Insert(150);

    std::cout << "Tree created with custom policy - Size: " << tree.Size() << "\n";
    std::cout << "Elements: ";
    tree.Iterate(0, static_cast<uint32_t>(tree.Size() - 1), [](int item) {
        std::cout << item << " ";
        return true;
    });
    std::cout << "\n";
}

void test_large_scale() {
    print_separator("Large Scale Data Test");

    BTreeX<int> tree;

    // Insert large amount of data
    const int N = 1000;
    for (int i = N; i >= 1; --i) {
        tree.Insert(i);
    }

    std::cout << "Inserted " << N << " elements\n";
    std::cout << "Tree height: " << tree.Height() << "\n";
    std::cout << "Node count: " << tree.NodeCount() << "\n";
    std::cout << "Element count: " << tree.Size() << "\n";

    // Verify elements
    for (int i = 1; i <= N; ++i) {
        assert(tree.Contains(i));
    }

    // Verify ranks
    for (int i = 1; i <= N; ++i) {
        auto rank = tree.GetRank(i);
        assert(rank.has_value());
        assert(rank.value() == static_cast<uint32_t>(i - 1));
    }

    std::cout << "All tests passed!\n";
}

int main() {
    std::cout << "========================================\n";
    std::cout << "   BTreeX Complete API Examples\n";
    std::cout << "========================================\n";

    test_basic_operations();
    test_insert_duplicate();
    test_delete();
    test_rank_operations();
    test_iteration();
    test_range_queries();
    test_from_rank();
    test_clear();
    test_force_update();
    test_delete_by_path();
    test_custom_policy();
    test_large_scale();

    print_separator("Complete");
    std::cout << "All tests passed!\n\n";

    return 0;
}
