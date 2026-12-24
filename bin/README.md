# Benchmark Scripts

This directory has scripts to measure performance over parameters and to plot the results, which are based on tools shared among benchmarks with cpp-benchmark: [cpp-benchmark-measure](https://github.com/dbgroup-nagoya-u/cpp-benchmark/tree/main/tools/measure) and [cpp-benchmark-plot](https://github.com/dbgroup-nagoya-u/cpp-benchmark/tree/main/tools/plot).

- [Files](#files)
- [Steps](#steps)
    - [1. Setup](#1-setup)
    - [2. Measure Performance](#2-measure-performance)
    - [3. Plot Results](#3-plot-results)
- [Config Files](#config-files)

## Files

- [`measure.py`](measure.py): runs `run_bench` for every combination of CLI options in a config file and outputs the results in CSV format.
- [`plot.py`](plot.py): converts CSV files into SVG or PDF figures.
- [`pyproject.toml`](pyproject.toml) and [`uv.lock`](uv.lock): dependencies of the scripts for uv.
- Sample config files of `measure.py`:
    - [`mcas.yaml`](mcas.yaml): MCAS implementations over the number of threads, the number of target words, and skew parameters, each of which is varied in turn for each write ratio. Implementations without back-off are measured only over the number of threads.
    - [`timeline.yaml`](timeline.yaml): MCAS implementations over time under high load (as many threads as CPUs or a half of them), measured with `--timeline_interval` and `--memory_timeline`. Implementations without back-off are also measured.
- Sample config files of `plot.py`, which list typical figures to be output at once:
    - [`fig_mcas.yaml`](fig_mcas.yaml): figures of results by `mcas.yaml`, including ablation studies of back-off, where implementations with and without it share a color and a marker (`ablation: true`).
    - [`fig_timeline.yaml`](fig_timeline.yaml): figures of results by `timeline.yaml`, including ablation studies of back-off as `fig_mcas.yaml`.
- [`labels.yaml`](labels.yaml): display names of MCAS implementations for `plot.py`, whose order fixes their styles among figures.

## Steps

Run the commands at the root of this repository.

### 1. Setup

Build `run_bench` in a release build (see [README.md](../README.md)) and install [uv](https://docs.astral.sh/uv/). The scripts need no other setup: they are run directly (e.g., `./bin/measure.py`) by `uv run` given in their shebangs, which finds [`pyproject.toml`](pyproject.toml) from the directory of the scripts and keeps a virtual environment `bin/.venv` in sync with it before running them. The first run thus creates the environment and installs the dependencies with the versions fixed by [`uv.lock`](uv.lock). See [the documentation of uv](https://docs.astral.sh/uv/concepts/projects/) for details.

### 2. Measure Performance

Check the number of runs first, which helps to estimate the total time of measurement, and then measure performance. The following commands output results of `mcas.yaml` to `bin/out/mcas.csv` and those of `timeline.yaml` to `bin/out/timeline.csv`.

```bash
# show the number of runs without running benchmarks
./bin/measure.py ./build/release/run_bench bin/mcas.yaml --dry-run

# measure and output results to CSV files (with progress in log files)
mkdir -p bin/out
./bin/measure.py ./build/release/run_bench bin/mcas.yaml \
  -o bin/out/mcas.csv 2> bin/out/mcas.log
./bin/measure.py ./build/release/run_bench bin/timeline.yaml \
  -o bin/out/timeline.csv 2> bin/out/timeline.log

# resume interrupted measurement
./bin/measure.py ./build/release/run_bench bin/mcas.yaml \
  -o bin/out/mcas.csv --resume 2>> bin/out/mcas.log
```

- The progress is output to the standard error with the date and time of each run, which also appears in the `datetime` column of results.
- If a run fails, the script reports it and continues the others, and finally exits with an error.
- An existing CSV file is not overwritten. `--append` adds results to it if its header matches, and creates it otherwise (e.g., `--vary skew_parameter -o bin/out/mcas.csv --append` to measure performance over skew parameters again).
- `--resume` skips the runs completed in the last measurement by its log (e.g., `bin/out/mcas.csv.log`, which is output beside the CSV file separately from the progress), and runs interrupted and failed ones again. The other arguments, `run_bench`, and the number of available CPUs must be the same, so do not rebuild `run_bench` until measurement finishes. Add `--dry-run` to show the number of remaining runs.
- The `cpus` column records the number of CPUs available in measurement, so that figures can select results with as many threads as CPUs by `num_thread=$cpus` regardless of machines.
- To bind CPUs and memory, run the script with `numactl` (e.g., `numactl -N 0 -m 0 ./bin/measure.py ...`). The benchmark processes inherit its policies, and the number of threads given by `max_cpus` and `divide_cpus` counts only the CPUs available to the script.

### 3. Plot Results

Output the figures listed in [`fig_mcas.yaml`](fig_mcas.yaml) and [`fig_timeline.yaml`](fig_timeline.yaml) at once, or a figure by giving a metric (`-y`), an x-axis (`-x`), and values of the other columns (`--where`). Each implementation is drawn as a line, and repeated results are averaged.

```bash
# output all the figures in the config files to bin/out/fig/{mcas,timeline} (`--only TEXT`
# selects those whose output paths contain the text)
./bin/plot.py --config bin/fig_mcas.yaml
./bin/plot.py --config bin/fig_timeline.yaml

# output a figure of throughput over the number of threads
./bin/plot.py bin/out/mcas.csv -o throughput \
  -y throughput -x num_thread --where write_ratio=0.5 target_num=3 skew_parameter=1.0

# output a figure of throughput over time until the first worker finished
./bin/plot.py bin/out/timeline.csv -o throughput_time \
  -y throughput -x time --trim-tail --where write_ratio=0.5 'num_thread=$cpus'

# output a figure of memory usage over time
./bin/plot.py bin/out/timeline.csv -o memory_time \
  -y rss -x time --trim-tail --where write_ratio=0.5 'num_thread=$cpus'
```

Metrics for `-y` are `throughput[:OP]`, `latency[:OP]:QUANTILE` (e.g., `latency:MCAS:0.99`), `latency[:OP]` (distributions with `-x percentile` or `--kind box`), and `rss` (memory usage with `-x time`), where `OP` is `Read`, `MCAS`, or `Total`. See `./bin/plot.py --help` and [the README of cpp-benchmark-plot](https://github.com/dbgroup-nagoya-u/cpp-benchmark/blob/main/tools/plot/README.md) for all the options and config files of figures.

## Config Files

A config file of `measure.py` lists competitors and CLI options of `run_bench`. Each competitor is run separately with its flag (e.g., `--lf_mwcas`), and the other keys are given as `--<name>=<value>`.

```yaml
repeat: 5  # repeat each benchmark (default: 1)

competitors: [lf_mwcas, lf_mwcas_weak, dlf_mwcas, casn, aopt]

num_thread: { divide_cpus: 8 }                         # available CPUs divided into eight parts
write_ratio: [0.05, 0.5, 1.0]                          # a list of values to be swept
skew_parameter: { start: 0.0, stop: 2.0, step: 0.25 }  # values at regular intervals
target_num: 3                                          # a fixed value
timeout: 1s                                            # not output as a column
```

- Give options that affect performance even if they are default ones (e.g., `arr_cap`), so that the results show them.
- Memory usage by `memory_timeline` excludes the array of target words and data for generating operations, which are common to competitors. It includes garbage collectors and descriptors of each implementation.
- To measure microsoft/pmwcas, build `run_bench` with `MWCAS_BENCH_USE_PMWCAS=ON` and add `pmwcas` to `competitors`.
- Options with `values` and `default` are varied one at a time, while the others are fixed to their defaults. `--vary` selects options to be varied.

  ```yaml
  num_thread:
    values: { divide_cpus: 8 }   # values to be swept
    default: { max_cpus: true }  # a value used while the other options are varied
  ```
- See [the README of cpp-benchmark-measure](https://github.com/dbgroup-nagoya-u/cpp-benchmark/blob/main/tools/measure/README.md) for all the forms of values and the format of output CSV files.
