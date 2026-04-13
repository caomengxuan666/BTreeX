# BTreeX Build Guide

## Build Modes

This project supports three build modes configured via CMakePresets:

### 1. Default Build (Release, Library Only)
Builds only the BTreeX library in Release mode.

```bash
cmake --preset default
cmake --build --preset default
```

**Components**: btreex library only

### 2. Development Build (Debug, All Components)
Builds all components in Debug mode for development and testing.

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

**Components**: btreex library + tests + examples + benchmarks

### 3. Release Benchmark (Performance Testing)
Builds library and benchmarks in Release mode for performance testing.

```bash
cmake --preset release-benchmark
cmake --build --preset release-benchmark
```

**Components**: btreex library + benchmarks

## Troubleshooting

### CMakePresets Not Working

If you encounter CMakePresets issues, use the traditional CMake approach:

```bash
# Default build
cmake -B build
cmake --build build

# Development build
cmake -B build-dev -DBUILD_DEV=ON
cmake --build build-dev
ctest --test-dir build-dev

# Release benchmark
cmake -B build-release-benchmark -DBUILD_RELEASE_BENCHMARK=ON
cmake --build build-release-benchmark
```

### CLion Integration

When using CLion with CMakePresets:
1. Go to File → Settings → Build, Execution, Deployment → CMake
2. Click "+" to add a new profile
3. Select "CMakePresets" as the build type
4. Choose the preset you want to use

**Important**: CLion may automatically add `-DCMAKE_BUILD_TYPE` when using presets. If you encounter conflicts, use the traditional approach or let CLion handle the configuration without manually specifying CMAKE_BUILD_TYPE.

### FetchContent Issues

If FetchContent fails to download dependencies:
1. Check your internet connection
2. Try clearing the CMake cache:
   ```bash
   rm -rf build*/_deps
   cmake --preset <preset-name>
   ```
3. Verify Git is installed and accessible

### Compiler Compatibility

- **Windows**: MSVC 2019+ (Visual Studio 16.10+)
- **Linux**: GCC 7+ or Clang 5+
- **macOS**: Clang (Xcode 10+)

## Project Structure

```
BTreeX/
├── BTreeX/              # Header-only library
│   └── btree_x.hpp
├── tests/               # Unit tests
│   ├── basic_test.cpp
│   └── CMakeLists.txt
├── benchmark/           # Performance benchmarks
│   ├── basic_benchmark.cpp
│   └── CMakeLists.txt
├── examples/            # Usage examples
│   ├── basic_example.cpp
│   └── CMakeLists.txt
├── CMakeLists.txt       # Main CMake configuration
├── CMakePresets.json    # Build presets
└── .gitignore          # Git ignore rules
```

## Dependencies

All dependencies are automatically fetched via FetchContent:
- **Google Test** (v1.15.2) - For unit testing
- **Google Benchmark** (v1.9.0) - For performance benchmarking
- **Abseil** (20240116.2) - For B+ tree comparison benchmarks

No manual installation required!

## Running Benchmarks

### Basic BTreeX Benchmarks
```bash
cmake --preset release-benchmark
cmake --build --preset release-benchmark
./build-release-benchmark/benchmark/btree_x_benchmark
```

### Comparison Benchmarks (BTreeX vs Abseil vs std::map)
```bash
./build-release-benchmark/benchmark/comparison_benchmark
```

This runs the same test cases on three different implementations:
- **BTreeX**: Our B+ tree with rank query support
- **Abseil B+ Tree**: Google's B+ tree implementation
- **std::map**: Standard library red-black tree (for reference)

### Abseil-Only Benchmarks
```bash
./build-release-benchmark/benchmark/absl_btree_benchmark
```

Detailed benchmarks of Abseil's B+ tree implementation alone.