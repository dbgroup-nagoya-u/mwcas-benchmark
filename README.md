# MwCAS Benchmark

[![Ubuntu 26.04](https://github.com/dbgroup-nagoya-u/mwcas-benchmark/actions/workflows/ubuntu_26.yaml/badge.svg?branch=main)](https://github.com/dbgroup-nagoya-u/mwcas-benchmark/actions/workflows/ubuntu_26.yaml) [![Ubuntu 24.04](https://github.com/dbgroup-nagoya-u/mwcas-benchmark/actions/workflows/ubuntu_24.yaml/badge.svg?branch=main)](https://github.com/dbgroup-nagoya-u/mwcas-benchmark/actions/workflows/ubuntu_24.yaml)

This repository measures throughput and latency of multi-word compare-and-swap (MwCAS) implementations in [mwcas](https://github.com/dbgroup-nagoya-u/mwcas) with workloads that read and swap words in an array.

- [Build](#build)
    - [Prerequisites](#prerequisites)
    - [Build Options](#build-options)
    - [Build and Run Unit Tests](#build-and-run-unit-tests)
- [Usage](#usage)
- [Workloads](#workloads)
    - [Competitors](#competitors)
    - [Words and Operations](#words-and-operations)
- [Acknowledgments](#acknowledgments)

## Build

### Prerequisites

```bash
sudo apt update && sudo apt install -y \
  build-essential \
  cmake
cd <path_to_your_workspace>
git clone https://github.com/dbgroup-nagoya-u/mwcas-benchmark.git
cd mwcas-benchmark
```

CMake fetches the dependencies during the configuration: [mwcas](https://github.com/dbgroup-nagoya-u/mwcas), [cpp-utility](https://github.com/dbgroup-nagoya-u/cpp-utility), [cpp-benchmark](https://github.com/dbgroup-nagoya-u/cpp-benchmark) with [Abseil](https://abseil.io/), and [GoogleTest](https://github.com/google/googletest) for unit tests.

#### Using An Efficient Memory Allocator

We use [mimalloc](https://github.com/microsoft/mimalloc) for efficient memory allocation in release builds by default (see `MWCAS_BENCH_OVERRIDE_MIMALLOC`). If mimalloc is not [installed](https://github.com/microsoft/mimalloc#macos-linux-bsd-etc), CMake fetches and builds it from GitHub.

### Build Options

#### Parameters for Benchmarking

- `MWCAS_BENCH_MAX_TARGET_NUM`: the maximum number of target words of MwCAS (default: `8`).
- `MWCAS_BENCH_USE_PMWCAS`: use [microsoft/pmwcas](https://github.com/microsoft/pmwcas) as a competitor if `ON` (default: `OFF`).
    - This requires `libnuma-dev` installed by `apt`.

#### Memory Allocation

- `MWCAS_BENCH_OVERRIDE_MIMALLOC`: override entire memory allocation with mimalloc if `ON`, or only in release builds (i.e., `CMAKE_BUILD_TYPE=Release`) if `AUTO` (default: `AUTO`).

#### Build Options for Unit Testing

- `MWCAS_BENCH_BUILD_TESTS`: build unit tests if `ON` (default: `OFF`).
- `MWCAS_BENCH_TEST_SANITIZER`: sanitizers for unit tests and their dependencies (default: `none`). They cannot be used with mimalloc.
    - `thread`: use ThreadSanitizer. We recommend Clang 18 or later.
    - `address`: use AddressSanitizer and UndefinedBehaviorSanitizer.

### Build and Run Unit Tests

```bash
cmake -S . -B build/release \
  -DCMAKE_BUILD_TYPE=Release \
  -DMWCAS_BENCH_BUILD_TESTS=ON
cmake --build build/release --parallel
ctest --test-dir build/release
```

## Usage

The following command displays available CLI options:

```bash
./build/release/run_bench --helpshort
```

For example, if you want to measure 3wCAS throughput of our lock-free implementation with 8 threads and without read operations, execute the following command:

```bash
./build/release/run_bench --lf_mwcas --target_num 3 --num_thread 8 --write_ratio 1.0
```

We parse CLI options by [Abseil Flags](https://abseil.io/docs/cpp/guides/flags), which is fetched with cpp-benchmark during the build. The common options of benchmarks (`--num_thread`, `--timeout`, `--seed`, `--affinity`, `--timeline_interval`, `--target_latency`, `--memory_timeline`, and `--csv`) are those of cpp-benchmark. Note the following points:

- `--num_thread` uses half of logical cores by default.
- `--timeout` and `--timeline_interval` require units (e.g., `600s`, `10m`, or `1h`); `--timeout` is ten seconds by default in this benchmark (overriding one hour of cpp-benchmark).

We prepare scripts in `bin` directory to measure performance over a variety of parameters and to plot the results (see [`bin/README.md`](bin/README.md)).

## Workloads

### Competitors

Each competitor is selected by its CLI option, and multiple options measure the competitors in turn.

| CLI Option | Implementation |
|:--|:--|
| `--lf_mwcas` | Lock-free MwCAS (`lock_free::MwCASDescriptor`) |
| `--lf_mwcas_weak` | Lock-free MwCAS with versions embedded in words (`lock_free::MwCASDescriptorWeak`) |
| `--dlf_mwcas` | Deadlock-free MwCAS (`deadlock_free::MwCASDescriptor`) |
| `--casn` | CASN (`lock_free::CASNDescriptor`) |
| `--aopt` | AOPT (`lock_free::AOPTDescriptor`) |
| `--lf_mwcas_no_backoff` | `--lf_mwcas` without back-off |
| `--casn_no_backoff` | `--casn` without back-off |
| `--aopt_no_backoff` | `--aopt` without back-off |
| `--pmwcas` | microsoft/pmwcas (only with `MWCAS_BENCH_USE_PMWCAS=ON`) |

The lock-free implementations wait with exponential back-off before helping other MwCAS operations (`MWCAS_USE_BACKOFF` of the mwcas library). Those with `_no_backoff` help them immediately for ablation studies, and are built from copies of the same sources in a different namespace (see [`cmake/mwcas_no_backoff.cmake`](cmake/mwcas_no_backoff.cmake)), so that a single binary has both of them.

### Words and Operations

The benchmark allocates an array of `--arr_cap` words (default: `1000000`), each of which occupies a cache line. Each worker selects words by Zipf's law with `--skew_parameter` (default: `1`; `0` for a uniform distribution) and executes one of the following operations:

- MwCAS: increments `--target_num` unique words (default: `3`) atomically, retrying until it succeeds.
- Read: reads a word by the algorithm of the competitor.

`--write_ratio` gives the ratio of write (i.e., MwCAS) operations (default: `0.5`). Frequently accessed words are scattered over the array, and the target words of each operation are sorted by their positions.

## Acknowledgments

This work is based on results obtained from project JPNP16007 commissioned by the New Energy and Industrial Technology Development Organization (NEDO). In addition, this work was supported partly by KAKENHI (JP16H01722, JP20K19804, JP22H03594, and JP25K21206).

We used Claude, an AI model developed by Anthropic, to assist with development tasks such as debugging.
