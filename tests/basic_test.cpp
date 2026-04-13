#include <gtest/gtest.h>
#include "../BTreeX/btree_x.hpp"

using namespace btreex;

class BTreeXTest : public ::testing::Test {
protected:
    BTreeX<int> tree;

    void SetUp() override {
        tree.Insert(10);
        tree.Insert(20);
        tree.Insert(15);
        tree.Insert(30);
        tree.Insert(25);
    }
};

TEST_F(BTreeXTest, InsertAndContains) {
    EXPECT_TRUE(tree.Contains(10));
    EXPECT_TRUE(tree.Contains(20));
    EXPECT_TRUE(tree.Contains(15));
    EXPECT_TRUE(tree.Contains(30));
    EXPECT_TRUE(tree.Contains(25));
    EXPECT_FALSE(tree.Contains(100));
}

TEST_F(BTreeXTest, InsertDuplicate) {
    size_t size_before = tree.Size();
    bool result = tree.Insert(10);
    EXPECT_FALSE(result);
    EXPECT_EQ(tree.Size(), size_before);
}

TEST_F(BTreeXTest, Delete) {
    size_t size_before = tree.Size();
    bool deleted = tree.Delete(15);
    EXPECT_TRUE(deleted);
    EXPECT_EQ(tree.Size(), size_before - 1);
    EXPECT_FALSE(tree.Contains(15));

    deleted = tree.Delete(100);
    EXPECT_FALSE(deleted);
    EXPECT_EQ(tree.Size(), size_before - 1);
}

TEST_F(BTreeXTest, SizeAndEmpty) {
    EXPECT_EQ(tree.Size(), 5);
    EXPECT_FALSE(tree.Empty());

    BTreeX<int> empty_tree;
    EXPECT_TRUE(empty_tree.Empty());
    EXPECT_EQ(empty_tree.Size(), 0);
}

TEST_F(BTreeXTest, GetRank) {
    auto rank = tree.GetRank(20);
    ASSERT_TRUE(rank.has_value());
    EXPECT_EQ(rank.value(), 2);

    auto nonexist_rank = tree.GetRank(100);
    EXPECT_FALSE(nonexist_rank.has_value());
}

TEST_F(BTreeXTest, Iterate) {
    std::vector<int> collected;
    tree.Iterate(0, tree.Size() - 1, [&collected](int item) {
        collected.push_back(item);
        return true;
    });

    EXPECT_EQ(collected.size(), 5);
    EXPECT_EQ(collected[0], 10);
    EXPECT_EQ(collected[1], 15);
    EXPECT_EQ(collected[2], 20);
    EXPECT_EQ(collected[3], 25);
    EXPECT_EQ(collected[4], 30);
}

TEST_F(BTreeXTest, FromRank) {
    for (uint32_t i = 0; i < tree.Size(); ++i) {
        auto path = tree.FromRank(i);
        EXPECT_FALSE(path.Empty());
    }
}

TEST_F(BTreeXTest, RangeQueries) {
    auto path_geq = tree.GEQ(22);
    ASSERT_FALSE(path_geq.Empty());
    EXPECT_EQ(path_geq.Terminal(), 25);

    auto path_leq = tree.GEQ(22);
    ASSERT_FALSE(path_leq.Empty());
    EXPECT_EQ(path_leq.Terminal(), 25);
}

TEST_F(BTreeXTest, Clear) {
    tree.Clear();
    EXPECT_TRUE(tree.Empty());
    EXPECT_EQ(tree.Size(), 0);
    EXPECT_FALSE(tree.Contains(10));
}

TEST_F(BTreeXTest, ForceUpdate) {
    tree.ForceUpdate(20, 25);
    EXPECT_FALSE(tree.Contains(20));
    EXPECT_TRUE(tree.Contains(25));
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
