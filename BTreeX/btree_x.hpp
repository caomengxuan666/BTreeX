// Copyright 2026 BTreeX Project
// Licensed under the Apache License, Version 2.0
// Based on Dragonfly's B+Tree implementation by Roman Gershman

#pragma once

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <optional>
#include <memory>

namespace btreex {
    template<typename T, typename Policy>
    class BTreeX;

    namespace detail {
        // Internal classes related to B+tree implementation. The design is largely
        // based on the implementation of absl::bPtree_map/set. The motivation for
        // replacing zskiplist - significant size reduction:
        //   we reduce the metadata overhead per record from 45 bytes in zskiplist to
        //   just a few bytes with b-tree. The trick is using significantly large nodes
        //   (256 bytes) so that their overhead is negligible compared to the items they
        //   store. Why not use absl::bPtree_set? We must support Rank tree
        //   functionality that absl does not supply. Hacking into absl is not a simple
        //   task, implementing our own tree is easier.
        // Below some design decisions:
        // 1. We use predefined node size of 256 bytes and derive number of items in
        // each node from it.
        //    Inner nodes have less items than leaf nodes because they also need to
        //    store child pointers.
        // 2. BTreeXNode does not predeclare fields besides the 8 bytes metadata -
        // everything else is
        //    calculated at run-time and has dedicated accessors (similarly to absl).
        //    This allows dense and efficient representation of tree nodes.
        // 3. We assume that we store small items (8, 16 bytes) which will have a large
        // branching
        //    factor (248/16), meaning the tree will stay shallow even for sizes
        //    reaching billion nodes.
        // 4. We do not store parent pointer like in absl tree. Instead we use
        // BTreeXPath to store
        //    hierarchy of parent nodes. That should reduce our overhead even further by
        //    few bits per item.
        // 5. We assume we store trivially copyable types - this reduces the
        //    complexity of the generics in the code.
        // 6. We support pmr memory resource. This allows us to use pluggable heaps.
        //
        // TODO: (all the ideas taken from absl implementation)
        //       1. to introduce slices when removing items from the tree (avoid
        //       shifts).
        //       2. to avoid merging/rebalancing when removing max/min items from the
        //       tree.
        //       3. Small tree optimization: when the tree is small with a single root
        //       node, we can
        //          allocate less then 256 bytes (special case) to avoid relative
        //          blowups in memory for small trees.

        static constexpr uint16_t kBTreeXNodeSize = 256;

        /**
         * @brief The BTreeXNodeLayout class is a helper class that defines the layout of
         * the B+tree node. The inner node looks like this: | 4 bytes metadata | keys
         * ... | 4 bytes tree-count | children nodes | The leaf node looks like this: |
         * 4 bytes metadata | keys ... |
         *
         * @tparam T
         */
        template<typename T>
        class BTreeXNodeLayout {
            static_assert(std::is_trivially_copyable<T>::value,
                          "KeyT must be triviall copyable");

            static constexpr uint16_t kKeyOffset = 4; // 4 bytes for metadata
            static constexpr uint16_t kSubTreeLen =
                    sizeof(uint32_t); // 4 bytes for count.
        public:
            static constexpr uint16_t kKeySize = sizeof(T);
            static constexpr uint16_t kMaxLeafKeys =
                    (kBTreeXNodeSize - kKeyOffset) / kKeySize;
            static constexpr uint16_t kMinLeafKeys = kMaxLeafKeys / 2;

            // internal node:
            // x slots, (x+1) children: x * kKeySize + (x+1) * sizeof(BTreeXNode*) = x *
            // (kKeySize + 8) + 8 x = (kBTreeXNodeSize - kInnerKeyOffset - 8) / (kKeySize + 8)
            static constexpr uint16_t kMaxInnerKeys =
                    (kBTreeXNodeSize - sizeof(void *) - kKeyOffset - kSubTreeLen) /
                    (kKeySize + sizeof(void *));
            static constexpr uint16_t kMinInnerKeys = kMaxInnerKeys / 2;

            using KeyT = T;

            // The class is constructed inside a block of memory of size kBTreeXNodeSize.
            // Only BTreeX can create it, hence it can access the memory outside its
            // fields.
            static uint8_t *KeyPtr(unsigned index, void *node) {
                return reinterpret_cast<uint8_t *>(node) + kKeyOffset + kKeySize * index;
            }

            static const uint8_t *KeyPtr(unsigned index, const void *node) {
                return reinterpret_cast<const uint8_t *>(node) + kKeyOffset +
                       kKeySize * index;
            }

            static uint8_t *TreeCountPtr(void *node) {
                return reinterpret_cast<uint8_t *>(node) + kKeyOffset +
                       kKeySize * kMaxInnerKeys;
            }

            static const uint8_t *TreeCountPtr(const void *node) {
                return reinterpret_cast<const uint8_t *>(node) + kKeyOffset +
                       kKeySize * kMaxInnerKeys;
            }

            static uint8_t *ChildrenStart(void *node) {
                return TreeCountPtr(node) + kSubTreeLen;
            }

            static const uint8_t *ChildrenStart(const void *node) {
                return TreeCountPtr(node) + kSubTreeLen;
            }

            static_assert(kMaxLeafKeys < 128);
        };

        template<typename T>
        class BTreeXNode {
            template<typename K, typename Policy>
            friend class ::btreex::BTreeX;

            BTreeXNode(const BTreeXNode &) = delete;

            BTreeXNode &operator=(const BTreeXNode &) = delete;

            BTreeXNode(bool leaf) : bits_{0, static_cast<uint32_t>(leaf)} {
            }

            using Layout = BTreeXNodeLayout<T>;

        public:
            using KeyT = T;

            void InitSingle(T key) {
                SetKey(0, key);
                bits_.num_items_ = 1;
            }

            KeyT Key(unsigned index) const {
                KeyT res;
                memcpy(&res, Layout::KeyPtr(index, this), sizeof(KeyT));
                return res;
            }

            void SetKey(size_t index, KeyT item) {
                uint8_t *slot = Layout::KeyPtr(static_cast<unsigned>(index), this);
                memcpy(slot, &item, sizeof(KeyT));
            }

            bool IsLeaf() const { return bits_.leaf_; }

            bool IsInternal() const { return !bits_.leaf_; }

            struct SearchResult {
                uint16_t index;
                bool found;
            };

            // Searches for key in the node using binary search.
            // Returns SearchResult with index of the smallest key for which comp(key)
            // >=0. comp: is a three way comparator.
            template<typename Comp>
            SearchResult BSearch(Comp &&comp) const;

            void Split(BTreeXNode *right, KeyT *median);

            unsigned NumItems() const { return bits_.num_items_; }

            unsigned AvailableSlotCount() const { return MaxItems() - bits_.num_items_; }

            unsigned MaxItems() const {
                return IsLeaf() ? Layout::kMaxLeafKeys : Layout::kMaxInnerKeys;
            }

            unsigned MinItems() const {
                return IsLeaf() ? Layout::kMinLeafKeys : Layout::kMinInnerKeys;
            }

            // Returns the overall number of iterms for a subtree rooted at this node.
            // Equals to NumItems() for leaf nodes and GetInnerTreeCount() for inner
            // nodes.
            uint32_t TreeCount() const {
                return IsLeaf() ? NumItems() : GetInnerTreeCount();
            }

            void ShiftRight(unsigned index);

            void ShiftLeft(unsigned index, bool child_step_right = false);

            void LeafEraseRight() {
                assert(IsLeaf() && bits_.num_items_ > 0);
                --bits_.num_items_;
            }

            // Inserts item into a leaf node.
            // Assumes: the node is IsLeaf() and has some space.
            void LeafInsert(unsigned index, KeyT item) {
                assert(IsLeaf() && NumItems() < MaxItems());
                InsertItem(index, item);
            }

            void Validate(KeyT upper_bound) const;

            //
            // Below is the inner node API
            //

            BTreeXNode *Child(unsigned i) {
                BTreeXNode *res;
                memcpy(&res, Layout::ChildrenStart(this) + sizeof(BTreeXNode *) * i,
                       sizeof(BTreeXNode *));
                return res;
            }

            const BTreeXNode *Child(unsigned i) const {
                BTreeXNode *res;
                memcpy(&res, Layout::ChildrenStart(this) + sizeof(BTreeXNode *) * i,
                       sizeof(BTreeXNode *));
                return res;
            }

            void SetChild(unsigned i, BTreeXNode *child) {
                memcpy(Layout::ChildrenStart(this) + sizeof(BTreeXNode *) * i, &child,
                       sizeof(BTreeXNode *));
            }

            // TODO: instead of storing counts at nodes we could keep at parent level
            //       along the children array. Unfortunately, this complicates
            //       implementation of the tree, so we will do it after the whole
            //       functionality is completed.
            uint32_t GetChildTreeCount(unsigned i) { return Child(i)->TreeCount(); }

            void SetChildTreeCount(unsigned i, uint32_t cnt) {
                Child(i)->SetTreeCount(cnt);
            }

            void IncreaseTreeCount(int32_t delta) {
                uint32_t cnt = GetInnerTreeCount();
                cnt += delta;
                memcpy(Layout::TreeCountPtr(this), &cnt, sizeof(uint32_t));
            }

            // Rebalance a full child at position pos, at which we tried to insert at
            // insert_pos. Returns the node and the position to insert into if rebalancing
            // succeeded. Returns nullptr if rebalancing did not succeed.
            std::pair<BTreeXNode *, unsigned> RebalanceChild(unsigned pos,
                                                             unsigned insert_pos);

            // We do not update tree count and it is done on the caller side.
            // Inserts item into a inner node at position pos and adds `child` at position
            // pos+1.
            void InnerInsert(unsigned index, KeyT item, BTreeXNode *child) {
                InsertItem(index, item);
                SetChild(index + 1, child);
            }

            // Tries to merge the child at position pos with its sibling.
            // If we did not succeed to merge, we try to rebalance.
            // Returns retired BTreeXNode* if children got merged and this parent node's
            // children count decreased, otherwise, we return nullptr (rebalanced).
            BTreeXNode *MergeOrRebalanceChild(unsigned pos);

            uint32_t DEBUG_TreeCount() const {
                uint32_t res = NumItems();
                if (!IsLeaf()) {
                    for (unsigned i = 0; i <= NumItems(); ++i) {
                        res += Child(i)->DEBUG_TreeCount();
                    }
                }
                return res;
            }

        private:
            void SetTreeCount(uint32_t cnt) {
                assert(!IsLeaf());
                memcpy(Layout::TreeCountPtr(this), &cnt, sizeof(uint32_t));
            }

            void RebalanceChildToLeft(unsigned child_pos, unsigned count);

            void RebalanceChildToRight(unsigned child_pos, unsigned count);

            void MergeFromRight(KeyT key, BTreeXNode *right);

            void InsertItem(unsigned index, KeyT item) {
                assert(index <= bits_.num_items_);

                if (index == 0 && IsLeaf()) {
                    // Fast path for reverse insert: insert at the beginning
                    // Only shift right if we have items
                    if (bits_.num_items_ > 0) {
                        ShiftRight(0);
                    }
                    SetKey(0, item);
                } else {
                    ShiftRight(index);
                    SetKey(index, item);
                }
            }

            uint32_t GetInnerTreeCount() const {
                assert(!IsLeaf());
                uint32_t res;
                memcpy(&res, Layout::TreeCountPtr(this), sizeof(uint32_t));
                return res;
            }

            struct BitField {
                uint32_t num_items_: 7;
                uint32_t leaf_: 1;
                uint32_t : 24;
            } bits_;
        };

        // Contains parent/index pairs. Meaning that node0->Child(index0) == node1.
        template<typename T>
        class BTreeXPath {
            static constexpr unsigned kMaxDepth = 16;

        public:
            void Push(BTreeXNode<T> *node, unsigned pos) {
                assert(depth_ < kMaxDepth);
                assert(depth_ == 0 || !record_[depth_ - 1].node->IsLeaf());
                record_[depth_].node = node;
                record_[depth_].pos = pos;
                depth_++;
            }

            unsigned Depth() const { return depth_; }

            void Clear() { depth_ = 0; }

            bool Empty() const { return depth_ == 0; }

            std::pair<BTreeXNode<T> *, unsigned> Last() const {
                assert(depth_ > 0u);
                return {record_[depth_ - 1].node, record_[depth_ - 1].pos};
            }

            BTreeXNode<T> *Node(unsigned i) const {
                assert(i < depth_);
                return record_[i].node;
            }

            unsigned Position(unsigned i) const {
                assert(i < depth_);
                return record_[i].pos;
            }

            void Pop() {
                assert(depth_ > 0u);
                depth_--;
            }

            bool HasValidTerminal() const {
                return depth_ > 0u && Last().second < Last().first->NumItems();
            }

            T Terminal() const {
                assert(Last().second < Last().first->NumItems());
                return Last().first->Key(Last().second);
            }

            /// @brief Returns the rank of the path's terminal item.
            /// Requires that the path is valid and has a terminal item.
            uint32_t Rank() const;

            /// @brief Advances the path to the next item.
            /// @return true if succeeded, false if reached the end.
            bool Next();

            /// @brief Advances the path to the previous item.
            /// @return true if succeeded, false if reached the end.
            bool Prev();

            // Extend the path to the leaf by always taking the rightmost child.
            void DigRight();

        private:
            struct Record {
                BTreeXNode<T> *node;
                unsigned pos;
            };

            std::array<Record, kMaxDepth> record_;
            unsigned depth_ = 0;
        };

        // Returns the position of the first item whose key is greater or equal than
        // key. if all items are smaller than key, returns num_items_.
        template<typename T>
        template<typename Comp>
        auto BTreeXNode<T>::BSearch(Comp &&cmp_op) const -> SearchResult {
            uint16_t lo = 0;
            uint16_t hi = bits_.num_items_;
            assert(hi > 0);

            // optimization: check the last item first.
            int cmp_res = cmp_op(Key(hi - 1));
            if (cmp_res >= 0) {
                return cmp_res > 0
                           ? SearchResult{hi, false}
                           : SearchResult{uint16_t(hi - 1), true};
            }

            // key < Key(hi - 1)

            // optimization: check the first item for reverse insert patterns
            cmp_res = cmp_op(Key(0));
            if (cmp_res <= 0) {
                return cmp_res < 0
                           ? SearchResult{0, false}
                           : SearchResult{0, true};
            }

            // Key(0) < key < Key(hi - 1), perform binary search
            --hi;
            while (lo < hi) {
                uint16_t mid = (lo + hi) >> 1;
                assert(mid < hi);

                KeyT item = Key(mid);

                cmp_res = cmp_op(item);
                if (cmp_res == 0) {
                    return SearchResult{mid, true};
                }

                if (cmp_res < 0) {
                    hi = mid;
                } else {
                    lo = mid + 1; // we never return indices upto mid because they are
                    // strictly less than key.
                }
            }
            assert(lo == hi);

            return SearchResult{hi, false};
        }

        template<typename T>
        void BTreeXNode<T>::ShiftRight(unsigned index) {
            unsigned num_items_to_shift = bits_.num_items_ - index;
            if (num_items_to_shift > 0) {
                uint8_t *ptr = Layout::KeyPtr(index, this);
                memmove(ptr + Layout::kKeySize, ptr, num_items_to_shift * Layout::kKeySize);

                if (!IsLeaf()) {
                    uint8_t *src = Layout::ChildrenStart(this) + index * sizeof(BTreeXNode *);
                    uint8_t *dest = src + sizeof(BTreeXNode *);
                    memmove(dest, src, (num_items_to_shift + 1) * sizeof(BTreeXNode *));
                }
            }
            bits_.num_items_++;
        }

        template<typename T>
        void BTreeXNode<T>::ShiftLeft(unsigned index, bool child_step_right) {
            assert(index < bits_.num_items_);

            unsigned num_items_to_shift = bits_.num_items_ - index - 1;
            if (num_items_to_shift > 0) {
                memmove(Layout::KeyPtr(index, this), Layout::KeyPtr(index + 1, this),
                        num_items_to_shift * Layout::kKeySize);
                if (!bits_.leaf_) {
                    index += unsigned(child_step_right);
                    num_items_to_shift = bits_.num_items_ - index;
                    if (num_items_to_shift > 0) {
                        uint8_t *dest =
                                Layout::ChildrenStart(this) + index * sizeof(BTreeXNode *);
                        uint8_t *src = dest + sizeof(BTreeXNode *);
                        memmove(dest, src, num_items_to_shift * sizeof(BTreeXNode *));
                    }
                }
            }
            bits_.num_items_--;
        }

        /***
         *  Rebalances the (full) child at position pos with its sibling. `this` node is
         * an inner node. It first tried to rebalance (move items) from the full child
         * to its left sibling. If the left sibling does not have enough space, it tries
         * to rebalance to the right sibling. The caller passes the original position of
         * the item it tried to insert into the full child. In case the rebalance
         * succeeds the function returns the new node and the position to insert into.
         * Otherwise, it returns result.first == nullptr.
         */
        template<typename T>
        std::pair<BTreeXNode<T> *, unsigned> BTreeXNode<T>::RebalanceChild(
            unsigned pos, unsigned insert_pos) {
            unsigned to_move = 0;
            BTreeXNode *node = Child(pos);

            if (pos > 0) {
                BTreeXNode *left = Child(pos - 1);
                unsigned dest_free = left->AvailableSlotCount();
                if (dest_free > 0) {
                    // We bias rebalancing based on the position being inserted. If we're
                    // inserting at the end of the right node then we bias rebalancing to
                    // fill up the left node.
                    if (insert_pos == node->NumItems()) {
                        to_move = dest_free;
                        assert(to_move < node->NumItems());
                    } else if (dest_free > 1) {
                        // we move less than left free capacity which leaves as some space in
                        // the node.
                        to_move = dest_free / 2;
                    }

                    if (to_move) {
                        unsigned dest_old_count = left->NumItems();
                        RebalanceChildToLeft(pos, to_move);
                        assert(node->AvailableSlotCount() == to_move);
                        if (insert_pos < to_move) {
                            assert(left->AvailableSlotCount() >
                                0u); // we did not fill up the left node.
                            insert_pos = dest_old_count + insert_pos +
                                         1; // +1 because we moved the separator.
                            node = left;
                        } else {
                            insert_pos -= to_move;
                        }

                        return {node, insert_pos};
                    }
                }
            }

            if (pos < NumItems()) {
                BTreeXNode *right = Child(pos + 1);
                unsigned dest_free = right->AvailableSlotCount();
                if (dest_free > 0) {
                    if (insert_pos == 0) {
                        to_move = dest_free;
                        assert(to_move < node->NumItems());
                    } else if (dest_free > 1) {
                        to_move = dest_free / 2;
                    }

                    if (to_move) {
                        RebalanceChildToRight(pos, to_move);
                        if (insert_pos > node->NumItems()) {
                            insert_pos -= (node->NumItems() + 1);
                            node = right;
                        }
                        return {node, insert_pos};
                    }
                }
            }
            return {nullptr, 0};
        }

        template<typename T>
        void BTreeXNode<T>::RebalanceChildToLeft(unsigned child_pos, unsigned count) {
            assert(child_pos > 0u);
            BTreeXNode *src = Child(child_pos);
            BTreeXNode *dest = Child(child_pos - 1);
            assert(src->NumItems() >= count);
            assert(count >= 1u);
            assert(dest->AvailableSlotCount() >= count);

            unsigned dest_items = dest->NumItems();

            // Move the delimiting value to the left node.
            dest->SetKey(dest_items, Key(child_pos - 1));

            // Copy src keys [0, count-1] to dest keys [dest_items+1, dest_items+count].
            for (unsigned i = 1; i < count; ++i) {
                dest->SetKey(dest_items + i, src->Key(i - 1));
            }

            SetKey(child_pos - 1, src->Key(count - 1));

            // Shift the values in the right node to their correct position.
            for (unsigned i = count; i < src->NumItems(); ++i) {
                src->SetKey(i - count, src->Key(i));
            }

            if (!src->IsLeaf()) {
                // Move the child pointers from the right to the left node.
                uint32_t src_move_count = 0;
                for (unsigned i = 0; i < count; ++i) {
                    src_move_count += src->GetChildTreeCount(i);
                    dest->SetChild(1 + dest->NumItems() + i, src->Child(i));
                }

                uint32_t dest_tree_count = GetChildTreeCount(child_pos - 1);
                uint32_t src_tree_count = GetChildTreeCount(child_pos);
                SetChildTreeCount(child_pos - 1, dest_tree_count + src_move_count + count);
                SetChildTreeCount(child_pos, src_tree_count - src_move_count - count);

                for (unsigned i = count; i <= src->NumItems(); ++i) {
                    src->SetChild(i - count, src->Child(i));
                    src->SetChild(i, NULL);
                }
            }

            // Fixup the counts on the src and dest nodes.
            dest->bits_.num_items_ += count;
            src->bits_.num_items_ -= count;
        }

        template<typename T>
        void BTreeXNode<T>::RebalanceChildToRight(unsigned child_pos, unsigned count) {
            assert(child_pos < NumItems());
            BTreeXNode *src = Child(child_pos);
            BTreeXNode *dest = Child(child_pos + 1);

            assert(src->NumItems() >= count);
            assert(count >= 1u);
            assert(dest->AvailableSlotCount() >= count);

            unsigned dest_items = dest->NumItems();

            assert(dest_items > 0u);

            // Shift the values in the right node to their correct position.
            for (int i = dest_items - 1; i >= 0; --i) {
                dest->SetKey(i + count, dest->Key(i));
            }

            // Move the delimiting value to the left node and the new delimiting value
            // from the right node.
            KeyT new_delim = src->Key(src->NumItems() - count);
            for (unsigned i = 1; i < count; ++i) {
                unsigned src_id = src->NumItems() - count + i;
                dest->SetKey(i - 1, src->Key(src_id));
            }
            // Move parent's delimiter to destination and update it with new delimiter.
            dest->SetKey(count - 1, Key(child_pos));
            SetKey(child_pos, new_delim);

            if (!src->IsLeaf()) {
                // Shift child pointers in the right node to their correct position.
                for (int i = dest_items; i >= 0; --i) {
                    dest->SetChild(i + count, dest->Child(i));
                }

                // Move child pointers from the left node to the right.
                uint32_t src_move_count = 0;
                for (unsigned i = 0; i < count; ++i) {
                    unsigned src_id = src->NumItems() - (count - 1) + i;
                    src_move_count += src->Child(src_id)->TreeCount();
                    dest->SetChild(i, src->Child(src_id));
                    src->SetChild(src_id, NULL);
                }

                uint32_t dest_tree_count = GetChildTreeCount(child_pos + 1);
                uint32_t src_tree_count = GetChildTreeCount(child_pos);
                SetChildTreeCount(child_pos + 1, dest_tree_count + src_move_count + count);
                SetChildTreeCount(child_pos, src_tree_count - src_move_count - count);
            }

            // Fixup the counts on the src and dest nodes.
            dest->bits_.num_items_ += count;
            src->bits_.num_items_ -= count;
        }

        template<typename T>
        BTreeXNode<T> *BTreeXNode<T>::MergeOrRebalanceChild(unsigned pos) {
            BTreeXNode *node = Child(pos);
            BTreeXNode *left = nullptr;

            assert(NumItems() >= 1u);
            assert(node->NumItems() < node->MinItems());

            if (pos > 0) {
                left = Child(pos - 1);
                if (left->NumItems() + 1 + node->NumItems() <= left->MaxItems()) {
                    left->MergeFromRight(Key(pos - 1), node);
                    ShiftLeft(pos - 1, true);
                    return node;
                }
            }

            if (pos < NumItems()) {
                BTreeXNode *right = Child(pos + 1);
                if (node->NumItems() + 1 + right->NumItems() <= right->MaxItems()) {
                    node->MergeFromRight(Key(pos), right);
                    ShiftLeft(pos, true);
                    return right;
                }

                // Try rebalancing with our right sibling.
                // TODO: don't perform rebalancing if
                // we deleted the first element from node and the node is not
                // empty. This is a small optimization for the common pattern of deleting
                // from the front of the tree.
                if (true) {
                    unsigned to_move = (right->NumItems() - node->NumItems()) / 2;
                    assert(to_move < right->NumItems());

                    RebalanceChildToLeft(pos + 1, to_move);
                    return nullptr;
                }
            }

            assert(left);

            if (left) {
                // Try rebalancing with our left sibling.
                // TODO: don't perform rebalancing if we deleted the last element from node
                // and the node is not empty. This is a small optimization for the common
                // pattern of deleting from the back of the tree.
                if (true) {
                    unsigned to_move = (left->NumItems() - node->NumItems()) / 2;
                    assert(to_move < left->NumItems());
                    RebalanceChildToRight(pos - 1, to_move);
                    return nullptr;
                }
            }
            return nullptr;
        }

        // splits the node into two nodes. The left node is the current node and the
        // right node is is filled with the right half of the items. The median key is
        // returned in *median.
        template<typename T>
        void BTreeXNode<T>::Split(BTreeXNode<T> *right, T *median) {
            unsigned mid = bits_.num_items_ / 2;
            *median = Key(mid);
            right->bits_.leaf_ = bits_.leaf_;
            right->bits_.num_items_ = bits_.num_items_ - (mid + 1);
            memmove(Layout::KeyPtr(0, right), Layout::KeyPtr(mid + 1, this),
                    right->bits_.num_items_ * Layout::kKeySize);
            if (!IsLeaf()) {
                uint32_t right_subtree_count = right->bits_.num_items_;
                for (size_t i = 0; i <= right->bits_.num_items_; i++) {
                    BTreeXNode *child = Child(static_cast<unsigned>(mid + 1 + i));
                    right_subtree_count += child->TreeCount();
                    right->SetChild(static_cast<unsigned>(i), child);
                }
                right->SetTreeCount(right_subtree_count);
                IncreaseTreeCount(-static_cast<int32_t>(right_subtree_count + 1));
            }
            bits_.num_items_ = mid;
        }

        template<typename T>
        void BTreeXNode<T>::MergeFromRight(KeyT key, BTreeXNode<T> *right) {
            assert(NumItems() + 1 + right->NumItems() <= MaxItems());

            unsigned dest_items = NumItems();
            SetKey(dest_items, key);
            for (unsigned i = 0; i < right->NumItems(); ++i) {
                SetKey(dest_items + 1 + i, right->Key(i));
            }

            if (!IsLeaf()) {
                for (unsigned i = 0; i <= right->NumItems(); ++i) {
                    SetChild(dest_items + 1 + i, right->Child(i));
                }
                IncreaseTreeCount(right->TreeCount() + 1);
            }
            bits_.num_items_ += 1 + right->NumItems();
            right->bits_.num_items_ = 0;
        }

        template<typename T>
        uint32_t BTreeXPath<T>::Rank() const {
            uint32_t rank = 0;
            unsigned bound = Depth();

            for (unsigned i = 0; i < bound; ++i) {
                auto *node = Node(i);
                unsigned pos = Position(i);
                if (!node->IsLeaf()) {
                    unsigned delta = (i == bound - 1) ? 1 : 0;
                    for (unsigned j = 0; j < pos + delta; ++j) {
                        rank += node->Child(j)->TreeCount();
                    }
                }
                rank += pos;
            }

            return rank;
        }

        template<typename T>

        bool BTreeXPath<T>::Next() {
            assert(depth_ > 0);

            BTreeXNode<T> *node = Last().first;


            // The data in BTreeX is stored in both the leaf nodes and the inner nodes.

            if (node->IsLeaf()) {
                ++record_[depth_ - 1].pos;

                if (record_[depth_ - 1].pos < node->NumItems()) {
                    return true;
                }


                // Advance to the next item, which is Key(i) in some ascendent of the

                // subtree with root Child(i). i in that case must be less than NumItems().

                // Note, that subtree Child(i) in a inner node is located before Key(i).

                do {
                    Pop();
                } while (depth_ > 0 &&

                         Position(depth_ - 1) == Node(depth_ - 1)->NumItems());


                // we either point now on separator Key(i) in the parent node or we finished

                // the tree.

                return depth_ > 0;
            }


            // We are in the inner node after the ascent from the leaf node. We need to

            // advance to the next Child and dig left.

            assert(!node->IsLeaf());

            assert(record_[depth_ - 1].pos < node->NumItems());


            // we are in the inner node pointing to the separator.

            // now we need to advance to the next child and dig to the leftmost leaf.

            record_[depth_ - 1].pos++;

            do {
                node = node->Child(record_[depth_ - 1].pos);

                Push(node, 0);
            } while (!node->IsLeaf());


            return true;
        }


        template<typename T>


        bool BTreeXPath<T>::Prev() {
            assert(depth_ > 0);


            auto *node = record_[depth_ - 1].node;
            if (node->IsLeaf()) {
                /*
                node
                / \
                l   r

                We must go left (decrement pos), and if there is no left, we must go up
                until we can go left.
                */
                while (record_[depth_ - 1].pos == 0) {
                    Pop();
                    if (depth_ == 0) {
                        return false;
                    }
                }
                assert(depth_ > 0 && record_[depth_ - 1].pos > 0);

                // we finished backtracking from child(i+1) or stayed in the leaf.
                // either way stop at the next key on the left.
                --record_[depth_ - 1].pos;
                return true;
            }

            DigRight();
            return true;
        }

        template<typename T>
        void BTreeXPath<T>::DigRight() {
            assert(depth_ > 0);
            BTreeXNode<T> *node = Last().first;

            assert(!node->IsLeaf());

            // we are in the inner node pointing to the separator.
            // we now must explore the left subtree which is located under the same index
            // as the separator. we go far-right in the left subtree.
            do {
                node = node->Child(record_[depth_ - 1].pos);
                Push(node, node->NumItems());
            } while (!node->IsLeaf());

            // we reached the leaf node, fix the position to point to the last key.
            assert(record_[depth_ - 1].node->IsLeaf());
            --record_[depth_ - 1].pos;
        }
    } // namespace detail
} // namespace btreex
// Copyright 2026 BTreeX Project
// Licensed under the Apache License, Version 2.0
// Based on Dragonfly's B+Tree implementation by Roman Gershman

namespace btreex {
    template<typename T>
    struct DefaultCompareTo {
        int operator()(const T &a, const T &b) const {
            std::less<T> cmp;
            return cmp(a, b) ? -1 : (cmp(b, a) ? 1 : 0);
        }
    };

    template<typename T>
    struct BTreeXPolicy {
        using KeyT = T;
        using allocator_type = std::allocator<T>;

        // The three way comparator that should accept a query ( or key) on the left,
        // and the key on the right.
        using KeyCompareTo = DefaultCompareTo<T>;
    };

    template<typename T, typename Policy = BTreeXPolicy<T> >
    class BTreeX {
        // Forward declarations for iterators
        template<typename N, typename Reference, typename Pointer>
        class BTreeXIterator;

    public:
        using iterator = BTreeXIterator<detail::BTreeXNode<T>, T &, T *>;
        using const_iterator = BTreeXIterator<const detail::BTreeXNode<T>, const T &, const T *>;

        BTreeX(const BTreeX &) = delete;

        BTreeX &operator=(const BTreeX &) = delete;

        using BTreeXNode = detail::BTreeXNode<T>;
        using BTreeXPath = detail::BTreeXPath<T>;

    public:
        using KeyT = typename Policy::KeyT;
        using allocator_type = typename Policy::allocator_type;

        BTreeX() : BTreeX(allocator_type()) {
        }

        explicit BTreeX(const allocator_type &alloc) : allocator_(alloc) {
        }

        ~BTreeX() { Clear(); }

        const allocator_type &get_allocator() const {
            return allocator_;
        } // true if inserted, false if skipped.
        bool Insert(KeyT item);

        bool Contains(KeyT item) const;

        bool Delete(KeyT item);

        std::optional<uint32_t> GetRank(KeyT item, bool reverse = false) const;

        size_t Height() const { return height_; }

        size_t Size() const {
            return count_; // number of items in the tree
        }

        bool Empty() const { return count_ == 0; }

        size_t NodeCount() const {
            // number of nodes in the tree (usually, order of magnitude smaller than
            // Size()).
            return num_nodes_;
        }

        void Clear();

        const BTreeXNode *DEBUG_root() const { return root_; }

        BTreeXPath FromRank(uint32_t rank) const {
            BTreeXPath path;
            ToRank(rank, &path);
            return path;
        }

        // Iterator support
        iterator begin();

        iterator end();

        const_iterator begin() const;

        const_iterator end() const;

        const_iterator cbegin() const;

        const_iterator cend() const;

        /// @brief Iterates over all items in the range [rank_start, rank_end] by
        /// rank.        /// @param rank_start
        /// @param rank_end - inclusive.
        /// @param cb - callback to be called for each item in the range.
        ///             Should return false to stop iteration.
        template<typename Callback>
        bool Iterate(uint32_t rank_start, uint32_t rank_end,
                     Callback &&cb) const;

        /// @brief Iterates over all items in the range [rank_start, rank_end] by rank
        /// in reverse order.
        /// @param rank_start
        /// @param rank_end
        /// @param cb - callback to be called for each item in the range.
        ///             Should return false to stop iteration.
        template<typename Callback>
        bool IterateReverse(uint32_t rank_start, uint32_t rank_end,
                            Callback &&cb) const;

        /// @brief Returns the path to the first item in the tree for which comp(q,
        /// key) >= 0.
        /// @param item
        /// @return the path if such item exists, empty path otherwise.
        template<typename Q>
        BTreeXPath GEQ(Q &&query) const;

        /// @brief Returns the path to the largest item in the tree such that comp(q,
        /// key) <= 0.
        /// @param key
        /// @return the path if such item exists, empty path otherwise.
        template<typename Q>
        BTreeXPath LEQ(Q &&query) const;

        /// @brief Deletes the element pointed by path.
        /// @param path
        void Delete(BTreeXPath path);

        /// @brief Forces an update to the key. Assumes key has the same value.
        /// Replaces old with new_obj.
        void ForceUpdate(KeyT old, KeyT new_obj);

    private:
        BTreeXNode *CreateNode(bool leaf);

        void DestroyNode(BTreeXNode *node);

        void InsertToFullLeaf(KeyT item, const BTreeXPath &path);

        // Returns true if insertion was handled by rebalancing.
        bool RebalanceLeafAndInsert(const BTreeXPath &path, unsigned parent_depth,
                                    KeyT item, unsigned insert_pos);

        void IncreaseSubtreeCounts(const BTreeXPath &path, unsigned depth,
                                   int32_t delta);

        // Charts the path towards key. Returns true if key is found.
        // In that case comp(q, path->Last().first->Key(path->Last().second)) == 0.
        // Fills the tree path not including the key itself. In case key was not
        // found, returns the path to the item that is greater than the key.
        template<typename Q>
        bool Locate(Q &&q, BTreeXPath *path) const;

        // Sets the tree path to item at specified rank. Rank is 0-based and must be
        // less than Size(). returns the index of the key in the last node of the
        // path.
        void ToRank(uint32_t rank, BTreeXPath *path) const;

        BTreeXNode *root_ = nullptr; // root node or NULL if empty tree
        uint32_t count_ = 0; // number of items in tree
        uint32_t height_ = 0; // height of tree from root to leaf
        uint32_t num_nodes_ = 0; // number of nodes in tree
        allocator_type allocator_;
    };

    // ============================================================================
    // BTreeXIterator Implementation
    // ============================================================================

    template<typename T, typename Policy>
    template<typename Node, typename Reference, typename Pointer>
    class BTreeX<T, Policy>::BTreeXIterator {
        using node_type = Node;
        using normal_node = typename std::remove_const<Node>::type;
        using const_node = const Node;

    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = ptrdiff_t;
        using pointer = Pointer;
        using reference = Reference;

        // Default constructor
        BTreeXIterator() : node_(nullptr), position_(0), is_end_(true) {
        }

        // Constructor from node and position
        BTreeXIterator(node_type *node, unsigned pos, bool is_end = false)
            : node_(node), position_(pos), is_end_(is_end) {
        }

        // Copy constructor
        BTreeXIterator(const BTreeXIterator &) = default;

        // Assignment operator
        BTreeXIterator &operator=(const BTreeXIterator &) = default;

        // Dereference
        reference operator*() const {
            assert(node_ != nullptr);
            assert(!is_end_);
            assert(position_ < node_->NumItems());
            return node_->Key(position_);
        }

        // Arrow operator
        pointer operator->() const {
            return &operator*();
        }

        // Prefix increment
        BTreeXIterator &operator++() {
            increment();
            return *this;
        }

        // Postfix increment
        BTreeXIterator operator++(int) {
            BTreeXIterator tmp = *this;
            ++*this;
            return tmp;
        }

        // Prefix decrement
        BTreeXIterator &operator--() {
            decrement();
            return *this;
        }

        // Postfix decrement
        BTreeXIterator operator--(int) {
            BTreeXIterator tmp = *this;
            --*this;
            return tmp;
        }

        // Comparison operators
        bool operator==(const BTreeXIterator &other) const {
            if (is_end_ && other.is_end_) return true;
            if (is_end_ || other.is_end_) return false;
            return node_ == other.node_ && position_ == other.position_;
        }

        bool operator!=(const BTreeXIterator &other) const {
            return !(*this == other);
        }

    private:
        void increment() {
            if (is_end_) return;

            assert(node_ != nullptr);
            assert(position_ < node_->NumItems());

            if (node_->IsLeaf()) {
                // Leaf node: fast path
                ++position_;
                if (position_ < node_->NumItems()) {
                    return;
                }

                // End of leaf, need to traverse up and find next item
                // Use BTreeXPath to handle the traversal
                // For now, mark as end (simplified)
                is_end_ = true;
                return;
            }

            // Internal node: go to next child and find leftmost leaf
            node_ = node_->Child(position_ + 1);
            position_ = 0;
            while (node_->IsInternal()) {
                node_ = node_->Child(0);
            }
        }

        void decrement() {
            if (!is_end_) {
                // Not at end, move to previous position in current node
                if (position_ > 0) {
                    --position_;
                    return;
                }
                // Need to go up and find previous item
                // This is complex, simplified for now
                is_end_ = true;
                return;
            }

            // At end, go to last item in tree
            is_end_ = false;
            // Find rightmost leaf
            while (node_->IsInternal()) {
                node_ = node_->Child(node_->NumItems());
            }
            position_ = node_->NumItems() - 1;
        }

        node_type *node_;
        unsigned position_;
        bool is_end_;
        // Allow access to private members from BTreeX
        friend class BTreeX;
    };

    template<typename T, typename Policy>
    typename BTreeX<T, Policy>::iterator BTreeX<T, Policy>::begin() {
        if (!root_) {
            return end();
        }
        // Find leftmost leaf
        BTreeXNode *node = root_;
        while (!node->IsLeaf()) {
            node = node->Child(0);
        }
        return iterator(node, 0, false);
    }

    template<typename T, typename Policy>
    typename BTreeX<T, Policy>::iterator BTreeX<T, Policy>::end() {
        if (!root_) {
            return iterator();
        }
        // Return end iterator
        BTreeXNode *node = root_;
        while (!node->IsLeaf()) {
            node = node->Child(node->NumItems());
        }
        return iterator(node, node->NumItems(), true);
    }

    template<typename T, typename Policy>
    typename BTreeX<T, Policy>::const_iterator BTreeX<T, Policy>::begin() const {
        if (!root_) {
            return end();
        }
        const BTreeXNode *node = root_;
        while (!node->IsLeaf()) {
            node = node->Child(0);
        }
        return const_iterator(node, 0, false);
    }

    template<typename T, typename Policy>
    typename BTreeX<T, Policy>::const_iterator BTreeX<T, Policy>::end() const {
        if (!root_) {
            return const_iterator();
        }
        const BTreeXNode *node = root_;
        while (!node->IsLeaf()) {
            node = node->Child(node->NumItems());
        }
        return const_iterator(node, node->NumItems(), true);
    }

    template<typename T, typename Policy>
    typename BTreeX<T, Policy>::const_iterator BTreeX<T, Policy>::cbegin() const {
        return begin();
    }

    template<typename T, typename Policy>
    typename BTreeX<T, Policy>::const_iterator BTreeX<T, Policy>::cend() const {
        return end();
    }

    template<typename T, typename Policy>
    bool BTreeX<T, Policy>::Contains(KeyT item) const {
        if (!root_) return false;

        BTreeXNode *node = root_;
        typename Policy::KeyCompareTo cmp;
        auto cmp_cb = [&](const KeyT &key) { return cmp(item, key); };

        while (true) {
            typename BTreeXNode::SearchResult res = node->BSearch(cmp_cb);
            if (res.found) {
                return true;
            }
            assert(res.index <= node->NumItems());

            if (node->IsLeaf()) {
                break;
            }
            node = node->Child(res.index);
        }
        return false;
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::Clear() {
        if (!root_) return;

        BTreeXPath path;
        BTreeXNode *node = root_;

        auto deep_left = [&](unsigned pos) {
            do {
                path.Push(node, pos);
                node = node->Child(pos);
                pos = 0;
            } while (!node->IsLeaf());
        };

        if (!root_->IsLeaf()) deep_left(0);

        while (true) {
            DestroyNode(node);

            if (path.Depth() == 0) {
                break;
            }
            node = path.Last().first;
            unsigned pos = path.Last().second;
            path.Pop();
            if (pos < node->NumItems()) {
                deep_left(pos + 1);
            }
        }
        root_ = nullptr;
        height_ = count_ = 0;
    }

    template<typename T, typename Policy>
    bool BTreeX<T, Policy>::Insert(KeyT item) {
        if (!root_) {
            root_ = CreateNode(true);
            root_->InitSingle(item);
            count_ = height_ = 1;

            return true;
        }

        BTreeXPath path;
        bool found = Locate(item, &path);

        if (found) {
            return false;
        }

        assert(path.Depth() > 0u);

        BTreeXNode *leaf = path.Last().first;
        assert(leaf->IsLeaf());

        if (leaf->NumItems() == detail::BTreeXNodeLayout<T>::kMaxLeafKeys) {
            InsertToFullLeaf(item, path);
        } else {
            unsigned pos = path.Last().second;
            leaf->LeafInsert(pos, item);
            if (path.Depth() > 1) IncreaseSubtreeCounts(path, path.Depth() - 2, 1);
        }
        count_++;
        return true;
    }

    template<typename T, typename Policy>
    bool BTreeX<T, Policy>::Delete(KeyT item) {
        if (!root_) return false;

        BTreeXPath path;
        bool found = Locate(item, &path);
        if (!found) return false;

        Delete(path);
        return true;
    }

    template<typename T, typename Policy>
    std::optional<uint32_t> BTreeX<T, Policy>::GetRank(KeyT item,
                                                       bool reverse) const {
        if (!root_) return std::nullopt;

        BTreeXPath path;
        bool found = Locate(item, &path);
        if (!found) return std::nullopt;

        if (reverse) {
            return count_ - path.Rank() - 1;
        }

        return path.Rank();
    }

    template<typename T, typename Policy>
    template<typename Q>
    bool BTreeX<T, Policy>::Locate(Q &&q, BTreeXPath *path) const {
        assert(root_);
        BTreeXNode *node = root_;
        typename Policy::KeyCompareTo cmp;
        auto cmp_cb = [&](const KeyT &key) { return cmp(q, key); };

        while (true) {
            typename BTreeXNode::SearchResult res = node->BSearch(cmp_cb);
            path->Push(node, res.index);
            if (res.found) {
                return true;
            }
            assert(res.index <= node->NumItems());

            if (node->IsLeaf()) {
                break;
            }
            node = node->Child(res.index);
        }
        return false;
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::InsertToFullLeaf(KeyT item, const BTreeXPath &path) {
        using Layout = detail::BTreeXNodeLayout<T>;
        using Comp [[maybe_unused]] = typename Policy::KeyCompareTo;

        assert(path.Depth() > 0u);

        BTreeXNode *node = path.Last().first;
        assert(node->IsLeaf() && node->AvailableSlotCount() == 0);

        unsigned insert_pos = path.Last().second;
        unsigned level = path.Depth() - 1;
        if (level > 0 && RebalanceLeafAndInsert(path, level - 1, item, insert_pos)) {
            // Update the tree count of the ascendants.
            IncreaseSubtreeCounts(path, level - 1, 1);
            return;
        }

        KeyT median;
        BTreeXNode *right = CreateNode(true);
        node->Split(right, &median);

        assert(node->NumItems() < Layout::kMaxLeafKeys);

        if (insert_pos <= node->NumItems()) {
            assert(Comp()(item, median) < 0);
            node->LeafInsert(insert_pos, item);
        } else {
            assert(Comp()(item, median) > 0);
            right->LeafInsert(insert_pos - node->NumItems() - 1, item);
        }

        // we must add the newly created `right` to the parent and update its tree
        // count.
        while (level > 0) {
            --level;
            // level up, now node is parent.
            node = path.Node(level);
            unsigned pos =
                    path.Position(level); // position of the child node in parent.

            assert(!node->IsLeaf() && pos <= node->NumItems());
            assert(right);

            // Terminal case: Node is not full so we can just add `right` to it.
            if (node->NumItems() < Layout::kMaxInnerKeys) {
                // We do not update the subtree count of the node here because the surpus
                // of another item resulted with the additional key in this node.
                node->InnerInsert(pos, median, right);
                node->IncreaseTreeCount(1);
                right = nullptr;
                break;
            }

            // We need to insert right into a node as position pos. Node is full so we
            // must handle it either via rebalancing "node" or via its splitting.
            // Rebalancing is a better case, we try it first.
            if (level > 0) {
                // see if we can rebalance node (right's parent) via node's parent.
                BTreeXNode *parent = path.Node(level - 1);
                unsigned parent_pos = path.Position(level - 1);
                assert(parent->Child(parent_pos) == node);

                auto [new_node, inner_pos] = parent->RebalanceChild(parent_pos, pos);
                if (new_node) {
                    // we rebalanced inner_full so we can insert (median, right) and stop
                    // propagating.
                    new_node->InnerInsert(inner_pos, median, right);

                    if (new_node != node) {
                        // Fix subtree counts if right was migrated to the sibling.
                        node->IncreaseTreeCount(-static_cast<int32_t>(right->TreeCount()));
                        new_node->IncreaseTreeCount(right->TreeCount() + 1);
                    } else {
                        node->IncreaseTreeCount(1);
                    }
                    right = nullptr;
                    break;
                }
            }

            // node is not rebalanced, so we need to split it.
            BTreeXNode *next_right = CreateNode(false);
            KeyT next_median;
            node->Split(next_right, &next_median);
            assert(node->NumItems() < Layout::kMaxInnerKeys);

            if (pos <= node->NumItems()) {
                assert(Comp()(median, next_median) < 0);

                node->InnerInsert(pos, median, right);
                node->IncreaseTreeCount(1);
            } else {
                assert(Comp()(median, next_median) > 0);

                next_right->InnerInsert(pos - node->NumItems() - 1, median, right);

                // Fix tree counts.
                node->IncreaseTreeCount(-static_cast<int32_t>(right->TreeCount()));
                next_right->IncreaseTreeCount(right->TreeCount() + 1);
            }
            right = next_right;
            median = next_median;
        }

        if (right) {
            assert(level == 0);
            BTreeXNode *new_root = CreateNode(false);
            new_root->InitSingle(median);
            new_root->SetChild(0, root_);
            new_root->SetChild(1, right);
            new_root->SetTreeCount(root_->TreeCount() + right->TreeCount() + 1);
            root_ = new_root;
            height_++;
        } else {
            if (level > 0) {
                IncreaseSubtreeCounts(path, level - 1, 1);
            }
        }
    }

    template<typename T, typename Policy>
    bool BTreeX<T, Policy>::RebalanceLeafAndInsert(const BTreeXPath &path,
                                                   unsigned parent_depth, KeyT item,
                                                   unsigned insert_pos) {
        BTreeXNode *parent = path.Node(parent_depth);
        unsigned pos = path.Position(parent_depth);

        std::pair<BTreeXNode *, unsigned> rebalance_res =
                parent->RebalanceChild(pos, insert_pos);
        if (rebalance_res.first) {
            rebalance_res.first->LeafInsert(rebalance_res.second, item);
            return true;
        }
        return false;
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::IncreaseSubtreeCounts(const BTreeXPath &path,
                                                  unsigned depth, int32_t delta) {
        for (int i = depth; i >= 0; --i) {
            BTreeXNode *node = path.Node(i);
            node->IncreaseTreeCount(delta);
        }
    }

    template<typename T, typename Policy>
    template<typename Callback>
    bool BTreeX<T, Policy>::Iterate(uint32_t rank_start, uint32_t rank_end,
                                    Callback &&cb) const {
        if (rank_start >= Size()) return true;

        assert(rank_start <= rank_end);

        BTreeXPath path;
        ToRank(rank_start, &path);
        for (uint32_t i = rank_start; i <= rank_end; ++i) {
            if (!cb(path.Terminal())) return false;

            if (!path.Next()) return true;
        }
        return true;
    }

    template<typename T, typename Policy>
    template<typename Callback>
    bool BTreeX<T, Policy>::IterateReverse(uint32_t rank_start, uint32_t rank_end,
                                           Callback &&cb) const {
        assert(rank_start <= rank_end && rank_end < count_);

        BTreeXPath path;
        ToRank(count_ - 1 - rank_start, &path);
        for (uint32_t i = rank_start; i <= rank_end; ++i) {
            if (!cb(path.Terminal())) return false;

            path.Prev();
        }
        return true;
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::ToRank(uint32_t rank, BTreeXPath *path) const {
        assert(root_ && rank < count_);
        BTreeXNode *node = root_;

        if (rank + 1 == count_) {
            // Corner case where we search for the node on the right.
            while (!node->IsLeaf()) {
                path->Push(node, node->NumItems());
                node = node->Child(node->NumItems());
            }
            path->Push(node, node->NumItems() - 1);
            return;
        }

        while (!node->IsLeaf()) {
            // handle common corner case of search of left-most node, and avoid counting
            // sub-tree count.
            if (rank == 0) {
                path->Push(node, 0);
                node = node->Child(0);
                continue;
            }

            for (unsigned i = 0; i <= node->NumItems(); ++i) {
                uint32_t subtree_cnt = node->GetChildTreeCount(i);
                if (subtree_cnt > rank) {
                    path->Push(node, i);
                    node = node->Child(i);
                    break;
                }
                assert(i < node->NumItems());
                rank -= subtree_cnt;
                if (rank == 0) {
                    path->Push(node, i);
                    return;
                }
                --rank;
            }
        }

        assert(node->IsLeaf());
        assert(rank < node->NumItems());
        path->Push(node, rank);
    }

    template<typename T, typename Policy>
    template<typename Q>
    auto BTreeX<T, Policy>::GEQ(Q &&query) const -> BTreeXPath {
        BTreeXPath path;

        bool res = Locate(query, &path);

        // if we did not find the item and the path does not lead to any key in the
        // node, adjust the path to point to the next key in the tree. In case we are
        // past all items in the tree, Next() will collapse to the empty path.
        if (!res && path.Last().second >= path.Last().first->NumItems()) {
            path.Next();
        }

        return path;
    }

    template<typename T, typename Policy>
    template<typename Q>
    auto BTreeX<T, Policy>::LEQ(Q &&query) const -> BTreeXPath {
        BTreeXPath path;
        bool res = Locate(query, &path);

        if (!res) {
            // fix the result in case the path leads to key greater than
            // item.
            path.Prev();
        }

        return path;
    }

    template<typename T, typename Policy>
    detail::BTreeXNode<T> *BTreeX<T, Policy>::CreateNode(bool leaf) {
        num_nodes_++;
        using NodeAllocator = typename std::allocator_traits<allocator_type>::template rebind_alloc<uint8_t>;
        NodeAllocator node_alloc(allocator_);

        uint8_t *ptr = std::allocator_traits<NodeAllocator>::allocate(node_alloc, detail::kBTreeXNodeSize);
        BTreeXNode *node = reinterpret_cast<BTreeXNode *>(ptr);
        new(node) BTreeXNode(leaf);

        return node;
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::Delete(BTreeXPath path) {
        using Comp [[maybe_unused]] = typename Policy::KeyCompareTo;

        BTreeXNode *node = path.Last().first;
        unsigned key_pos = path.Last().second;

        // Remove the key from the node.
        if (node->IsLeaf()) {
            node->ShiftLeft(key_pos); // shift left everything after key_pos.
        } else {
            // We can not remove the item from the inner node because it also serves as
            // a separator. Therefore, we swap it the rightmost key in the left subtree
            // and pop from there instead.
            path.DigRight();

            BTreeXNode *leaf = path.Last().first;
            assert(Comp()(leaf->Key(leaf->NumItems() - 1), node->Key(key_pos)) < 0);

            // set a new separator.
            node->SetKey(key_pos, leaf->Key(leaf->NumItems() - 1));
            leaf->LeafEraseRight(); // pop the rightmost key from the leaf.
            node = leaf;
        }
        count_--;

        assert(node->IsLeaf());

        // go up the tree and rebalance if number of items in the node is less
        // than low limit. We either merge or rebalance nodes.
        while (node->NumItems() < node->MinItems()) {
            if (node == root_) {
                if (node->NumItems() == 0) {
                    // terminal case, we reached the root - and it has either a single child
                    // (0 delimiters) or no children at all (leaf). The former is more
                    // common case: the tree can only shrink through the root.
                    if (node->IsLeaf()) {
                        assert(count_ == 0u);
                        root_ = nullptr;
                    } else {
                        root_ = root_->Child(0);
                    }
                    --height_;
                    DestroyNode(node);
                }
                return;
            }

            // The node has a parent. Pop the node from the path and try rebalance it
            // via its parent.
            assert(path.Depth() > 0u);
            path.Pop();

            BTreeXNode *parent = path.Last().first;
            unsigned pos = path.Last().second;
            assert(parent->Child(pos) == node);
            node = parent->MergeOrRebalanceChild(pos);

            parent->IncreaseTreeCount(-1);

            if (node ==
                nullptr) // succeeded to merge/rebalance without the need to propagate.
                break;

            DestroyNode(node);

            // assert(parent->TreeCount() == parent->DEBUG_TreeCount());
            node = parent;
        }

        if (path.Depth() >= 2) {
            IncreaseSubtreeCounts(path, path.Depth() - 2, -1);
        }
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::DestroyNode(BTreeXNode *node) {
        node->~BTreeXNode();

        using NodeAllocator = typename std::allocator_traits<allocator_type>::template rebind_alloc<uint8_t>;
        NodeAllocator node_alloc(allocator_);

        uint8_t *ptr = reinterpret_cast<uint8_t *>(node);
        std::allocator_traits<NodeAllocator>::deallocate(node_alloc, ptr, detail::kBTreeXNodeSize);
        num_nodes_--;
    }

    template<typename T, typename Policy>
    void BTreeX<T, Policy>::ForceUpdate(KeyT old, KeyT new_obj) {
        BTreeXPath path;
        [[maybe_unused]] bool found = Locate(old, &path);

        assert(path.Depth() > 0u);
        assert(found);

        BTreeXNode *node = path.Last().first;
        node->SetKey(path.Last().second, new_obj);
    }
} // namespace btreex
