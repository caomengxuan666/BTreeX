#include <benchmark/benchmark.h>
#include "../BTreeX/btree_x.hpp"

using namespace btreex;

static void BM_Insert(benchmark::State& state) {
    for (auto _ : state) {
        BTreeX<int> tree;
        for (int i = 0; i < state.range(0); ++i) {
            tree.Insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_InsertReverse(benchmark::State& state) {
    for (auto _ : state) {
        BTreeX<int> tree;
        for (int i = state.range(0); i >= 0; --i) {
            tree.Insert(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_Contains(benchmark::State& state) {
    BTreeX<int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.Insert(i);
    }

    for (auto _ : state) {
        for (int i = 0; i < state.range(0); ++i) {
            benchmark::DoNotOptimize(tree.Contains(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_Delete(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        BTreeX<int> tree;
        for (int i = 0; i < state.range(0); ++i) {
            tree.Insert(i);
        }
        state.ResumeTiming();

        for (int i = 0; i < state.range(0); ++i) {
            tree.Delete(i);
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_GetRank(benchmark::State& state) {
    BTreeX<int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.Insert(i);
    }

    for (auto _ : state) {
        for (int i = 0; i < state.range(0); ++i) {
            benchmark::DoNotOptimize(tree.GetRank(i));
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_Iterate(benchmark::State& state) {
    BTreeX<int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.Insert(i);
    }

    for (auto _ : state) {
        uint64_t sum = 0;
        tree.Iterate(0, static_cast<uint32_t>(tree.Size() - 1), [&sum](int item) {
            sum += item;
            return true;
        });
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

static void BM_RangeQuery(benchmark::State& state) {
    BTreeX<int> tree;
    for (int i = 0; i < state.range(0); ++i) {
        tree.Insert(i);
    }

    for (auto _ : state) {
        benchmark::DoNotOptimize(tree.GEQ(state.range(0) / 2));
        benchmark::DoNotOptimize(tree.LEQ(state.range(0) / 2));
    }
    state.SetItemsProcessed(state.iterations() * 2);
}

// Register benchmarks with different sizes
BENCHMARK(BM_Insert)->Range(10, 10000);
BENCHMARK(BM_InsertReverse)->Range(10, 10000);
BENCHMARK(BM_Contains)->Range(10, 10000);
BENCHMARK(BM_Delete)->Range(10, 10000);
BENCHMARK(BM_GetRank)->Range(10, 10000);
BENCHMARK(BM_Iterate)->Range(10, 10000);
BENCHMARK(BM_RangeQuery)->Range(10, 10000);

BENCHMARK_MAIN();