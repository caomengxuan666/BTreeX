
#include <benchmark/benchmark.h>
#include <absl/container/btree_map.h>
#include <absl/container/btree_set.h>
#include <map>
#include <set>

using namespace std;

// ============================================================================
// Abseil B+ Tree Benchmarks
// ============================================================================

static void BM_AbslBTreeMap_Insert(benchmark::State& state) {
    for (auto _ : state) {
        absl::btree_map<int, int> tree;
        for (int i = 0; i < state.range(0); ++i) {
            tree.insert({i, i});
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeMap_InsertReverse(benchmark::State& state) {
    for (auto _ : state) {
        absl::btree_map<int, int> tree;
        for (int i = state.range(0); i >= 0; --i) {
            tree.insert({i, i});
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeMap_Find(benchmark::State& state) {
    absl::btree_map<int, int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert({i, i});
    }

    for (auto _ : state) {
        for (int i = 0; i < state.range(0); ++i) {
            benchmark::DoNotOptimize(tree.find(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeMap_Delete(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        absl::btree_map<int, int> tree;
        for (int i = 0; i < state.range(0); ++i) {
            tree.insert({i, i});
        }
        state.ResumeTiming();

        for (int i = 0; i < state.range(0); ++i) {
            tree.erase(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeMap_Iterate(benchmark::State& state) {
    absl::btree_map<int, int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert({i, i});
    }

    for (auto _ : state) {
        uint64_t sum = 0;
        for (const auto& [key, value] : tree) {
            sum += value;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeMap_LowerUpperBound(benchmark::State& state) {
    absl::btree_map<int, int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert({i, i});
    }

    for (auto _ : state) {
        benchmark::DoNotOptimize(tree.lower_bound(state.range(0) / 2));
        benchmark::DoNotOptimize(tree.upper_bound(state.range(0) / 2));
    }
    state.SetItemsProcessed(state.iterations() * 2);
}

// BTree Set benchmarks
static void BM_AbslBTreeSet_Insert(benchmark::State& state) {
    for (auto _ : state) {
        absl::btree_set<int> tree;
        for (int i = 0; i < state.range(0); ++i) {
            tree.insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeSet_Find(benchmark::State& state) {
    absl::btree_set<int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert(i);
    }

    for (auto _ : state) {
        for (int i = 0; i < state.range(0); ++i) {
            benchmark::DoNotOptimize(tree.find(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_AbslBTreeSet_Iterate(benchmark::State& state) {
    absl::btree_set<int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert(i);
    }

    for (auto _ : state) {
        uint64_t sum = 0;
        for (int value : tree) {
            sum += value;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

// std::map (Red-Black Tree) for comparison
static void BM_StdMap_Insert(benchmark::State& state) {
    for (auto _ : state) {
        map<int, int> tree;
        for (int i = 0; i < state.range(0); ++i) {
            tree.insert({i, i});
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_StdMap_Find(benchmark::State& state) {
    map<int, int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert({i, i});
    }

    for (auto _ : state) {
        for (int i = 0; i < state.range(0); ++i) {
            benchmark::DoNotOptimize(tree.find(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_StdMap_Iterate(benchmark::State& state) {
    map<int, int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.insert({i, i});
    }

    for (auto _ : state) {
        uint64_t sum = 0;
        for (const auto& [key, value] : tree) {
            sum += value;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

// Register benchmarks with different sizes
BENCHMARK(BM_AbslBTreeMap_Insert)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeMap_InsertReverse)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeMap_Find)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeMap_Delete)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeMap_Iterate)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeMap_LowerUpperBound)->Range(10, 10000);

BENCHMARK(BM_AbslBTreeSet_Insert)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeSet_Find)->Range(10, 10000);
BENCHMARK(BM_AbslBTreeSet_Iterate)->Range(10, 10000);

BENCHMARK(BM_StdMap_Insert)->Range(10, 10000);
BENCHMARK(BM_StdMap_Find)->Range(10, 10000);
BENCHMARK(BM_StdMap_Iterate)->Range(10, 10000);

BENCHMARK_MAIN();