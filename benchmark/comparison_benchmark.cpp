#include <benchmark/benchmark.h>
#include "../BTreeX/btree_x.hpp"
#include <absl/container/btree_map.h>
#include <absl/container/btree_set.h>
#include "stx/btree_map.h"
#include "stx/btree_set.h"
#include <map>
#include <set>

using namespace btreex;
using namespace std;

// ============================================================================
// Comparison Benchmarks: BTreeX vs Abseil B+ Tree vs std::map
// ============================================================================

// Common sizes for comparison
constexpr int kSmallSize = 100;
constexpr int kMediumSize = 1000;
constexpr int kLargeSize = 10000;

// ============================================================================
// 1. Insert Performance Comparison
// ============================================================================

static void BM_Compare_Insert_Sequential(benchmark::State& state) {
    const int n = state.range(0);
    
    for (auto _ : state) {
        BTreeX<int> btree_x;
        for (int i = 0; i < n; ++i) {
            btree_x.Insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Insert_Sequential_Absl(benchmark::State& state) {
    const int n = state.range(0);
    
    for (auto _ : state) {
        absl::btree_set<int> tree;
        for (int i = 0; i < n; ++i) {
            tree.insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Insert_Sequential_StdMap(benchmark::State& state) {
    const int n = state.range(0);
    
    for (auto _ : state) {
        set<int> tree;
        for (int i = 0; i < n; ++i) {
            tree.insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

// ============================================================================
// 2. Find/Contains Performance Comparison
// ============================================================================

static void BM_Compare_Find(benchmark::State& state) {
    const int n = state.range(0);
    
    // BTreeX - initialize data once
    BTreeX<int> btree_x;
    for (int i = 0; i < n; ++i) {
        btree_x.Insert(i);
    }
    
    // Now time the find operations
    for (auto _ : state) {
        for (int i = 0; i < n; ++i) {
            benchmark::DoNotOptimize(btree_x.Contains(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Find_Absl(benchmark::State& state) {
    const int n = state.range(0);
    
    absl::btree_set<int> tree;
    for (int i = 0; i < n; ++i) {
        tree.insert(i);
    }
    
    for (auto _ : state) {
        for (int i = 0; i < n; ++i) {
            benchmark::DoNotOptimize(tree.find(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Find_StdMap(benchmark::State& state) {
    const int n = state.range(0);
    
    set<int> tree;
    for (int i = 0; i < n; ++i) {
        tree.insert(i);
    }
    
    for (auto _ : state) {
        for (int i = 0; i < n; ++i) {
            benchmark::DoNotOptimize(tree.find(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

// ============================================================================
// 3. Iterate Performance Comparison
// ============================================================================

static void BM_Compare_Iterate(benchmark::State& state) {
    const int n = state.range(0);
    
    // BTreeX - initialize data once
    BTreeX<int> btree_x;
    for (int i = 0; i < n; ++i) {
        btree_x.Insert(i);
    }
    
    for (auto _ : state) {
        uint64_t sum = 0;
        btree_x.Iterate(0, static_cast<uint32_t>(n - 1), [&sum](int item) {
            sum += item;
            return true;
        });
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Iterate_Absl(benchmark::State& state) {
    const int n = state.range(0);
    
    absl::btree_set<int> tree;
    for (int i = 0; i < n; ++i) {
        tree.insert(i);
    }
    
    for (auto _ : state) {
        uint64_t sum = 0;
        for (int value : tree) {
            sum += value;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Iterate_StdMap(benchmark::State& state) {
    const int n = state.range(0);
    
    set<int> tree;
    for (int i = 0; i < n; ++i) {
        tree.insert(i);
    }
    
    for (auto _ : state) {
        uint64_t sum = 0;
        for (int value : tree) {
            sum += value;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * n);
}

// ============================================================================
// 4. Range Query Performance Comparison
// ============================================================================

static void BM_Compare_RangeQuery(benchmark::State& state) {
    const int n = state.range(0);
    
    // Setup
    BTreeX<int> btree_x;
    for (int i = 0; i < n; ++i) {
        btree_x.Insert(i);
    }
    
    for (auto _ : state) {
        benchmark::DoNotOptimize(btree_x.GEQ(n / 2));
        benchmark::DoNotOptimize(btree_x.LEQ(n / 2));
    }
    state.SetItemsProcessed(state.iterations() * 2);
}

static void BM_Compare_RangeQuery_Absl(benchmark::State& state) {
    const int n = state.range(0);
    
    absl::btree_set<int> tree;
    for (int i = 0; i < n; ++i) {
        tree.insert(i);
    }
    
    for (auto _ : state) {
        benchmark::DoNotOptimize(tree.lower_bound(n / 2));
        benchmark::DoNotOptimize(tree.upper_bound(n / 2));
    }
    state.SetItemsProcessed(state.iterations() * 2);
}

static void BM_Compare_RangeQuery_StdMap(benchmark::State& state) {
    const int n = state.range(0);
    
    set<int> tree;
    for (int i = 0; i < n; ++i) {
        tree.insert(i);
    }
    
    for (auto _ : state) {
        benchmark::DoNotOptimize(tree.lower_bound(n / 2));
        benchmark::DoNotOptimize(tree.upper_bound(n / 2));
    }
    state.SetItemsProcessed(state.iterations() * 2);
}

// ============================================================================
// 5. Rank Query Performance Comparison (BTreeX Only)
// ============================================================================

static void BM_Compare_GetRank(benchmark::State& state) {
    const int n = state.range(0);
    
    // Setup
    BTreeX<int> btree_x;
    for (int i = 0; i < n; ++i) {
        btree_x.Insert(i);
    }
    
    for (auto _ : state) {
        for (int i = 0; i < n; ++i) {
            benchmark::DoNotOptimize(btree_x.GetRank(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

// ============================================================================
// 6. FromRank Performance Comparison (BTreeX Only)
// ============================================================================

static void BM_Compare_FromRank(benchmark::State& state) {
    const int n = state.range(0);
    
    // Setup
    BTreeX<int> btree_x;
    for (int i = 0; i < n; ++i) {
        btree_x.Insert(i);
    }
    
    for (auto _ : state) {
        for (int i = 0; i < n; ++i) {
            benchmark::DoNotOptimize(btree_x.FromRank(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

// ============================================================================
// 7. STX B+ Tree Comparison (True B+ Tree)
// ============================================================================

static void BM_Compare_Insert_Sequential_STX(benchmark::State& state) {
    const int n = state.range(0);
    
    for (auto _ : state) {
        stx::btree_set<int> stx_btree;
        for (int i = 0; i < n; ++i) {
            stx_btree.insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Find_STX(benchmark::State& state) {
    const int n = state.range(0);
    
    stx::btree_set<int> stx_btree;
    for (int i = 0; i < n; ++i) {
        stx_btree.insert(i);
    }
    
    for (auto _ : state) {
        for (int i = 0; i < n; ++i) {
            benchmark::DoNotOptimize(stx_btree.find(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_Iterate_STX(benchmark::State& state) {
    const int n = state.range(0);
    
    stx::btree_set<int> stx_btree;
    for (int i = 0; i < n; ++i) {
        stx_btree.insert(i);
    }
    
    for (auto _ : state) {
        uint64_t sum = 0;
        for (auto it = stx_btree.begin(); it != stx_btree.end(); ++it) {
            sum += *it;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * n);
}

static void BM_Compare_RangeQuery_STX(benchmark::State& state) {
    const int n = state.range(0);
    
    stx::btree_set<int> stx_btree;
    for (int i = 0; i < n; ++i) {
        stx_btree.insert(i);
    }
    
    for (auto _ : state) {
        uint64_t count = 0;
        auto lower = stx_btree.lower_bound(n / 2);
        auto upper = stx_btree.upper_bound(n / 2 + 10);
        for (auto it = lower; it != upper; ++it) {
            count++;
        }
        benchmark::DoNotOptimize(count);
    }
    state.SetItemsProcessed(state.iterations() * 11);
}

// ============================================================================
// Register Comparison Benchmarks
// ============================================================================

// Insert comparison
BENCHMARK(BM_Compare_Insert_Sequential)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Insert_Sequential_Absl)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Insert_Sequential_StdMap)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Insert_Sequential_STX)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);

// Find comparison
BENCHMARK(BM_Compare_Find)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Find_Absl)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Find_StdMap)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Find_STX)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);

// Iterate comparison
BENCHMARK(BM_Compare_Iterate)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Iterate_Absl)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Iterate_StdMap)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_Iterate_STX)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);

// Range query comparison
BENCHMARK(BM_Compare_RangeQuery)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_RangeQuery_Absl)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_RangeQuery_StdMap)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_RangeQuery_STX)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);

// BTreeX unique features
BENCHMARK(BM_Compare_GetRank)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);
BENCHMARK(BM_Compare_FromRank)->Arg(kSmallSize)->Arg(kMediumSize)->Arg(kLargeSize);

BENCHMARK_MAIN();