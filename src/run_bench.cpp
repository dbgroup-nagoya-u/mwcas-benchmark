/*
 * Copyright 2021 Database Group, Nagoya University
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// C++ standard libraries
#include <cstddef>
#include <exception>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

// external libraries
#include <absl/flags/flag.h>
#include <absl/flags/parse.h>
#include <absl/flags/usage.h>
#include <absl/time/time.h>

// our libraries
#include <dbgroup/atomic/mwcas/utility.hpp>
#include <dbgroup/benchmark/absl_flags.hpp>
#include <dbgroup/benchmark/benchmarker.hpp>
#include <dbgroup/benchmark/validator.hpp>

// local sources
#include "dbgroup/mwcas_benchmark/operation_engine.hpp"
#include "dbgroup/mwcas_benchmark/target.hpp"

/*############################################################################*
 * Command line arguments
 *############################################################################*/

// NOLINTBEGIN(cert-err58-cpp,cppcoreguidelines-avoid-non-const-global-variables,modernize-use-trailing-return-type)

// --num_thread, --timeout, --seed, --affinity, --timeline_interval,
// --target_latency, --csv, and --memory_timeline are defined by cpp-benchmark

/*############################################################################*
 * Options for selecting competitors
 *############################################################################*/

ABSL_FLAG(  //
    bool,
    lf_mwcas,
    false,
    "Use lock-free MwCAS as a competitor.");

ABSL_FLAG(  //
    bool,
    lf_mwcas_weak,
    false,
    "Use lock-free MwCAS with versions embedded in words as a competitor.");

ABSL_FLAG(  //
    bool,
    dlf_mwcas,
    false,
    "Use deadlock-free MwCAS as a competitor.");

ABSL_FLAG(  //
    bool,
    casn,
    false,
    "Use the CASN algorithm as a competitor.");

ABSL_FLAG(  //
    bool,
    aopt,
    false,
    "Use the AOPT algorithm as a competitor.");

ABSL_FLAG(  //
    bool,
    lf_mwcas_no_backoff,
    false,
    "Use lock-free MwCAS without back-off before helping as a competitor.");

ABSL_FLAG(  //
    bool,
    casn_no_backoff,
    false,
    "Use the CASN algorithm without back-off before helping as a competitor.");

ABSL_FLAG(  //
    bool,
    aopt_no_backoff,
    false,
    "Use the AOPT algorithm without back-off before helping as a competitor.");

#ifdef MWCAS_BENCH_USE_PMWCAS
ABSL_FLAG(  //
    bool,
    pmwcas,
    false,
    "Use microsoft/pmwcas as a competitor.");
#endif

/*############################################################################*
 * Options for controlling workloads
 *############################################################################*/

ABSL_FLAG(  //
    size_t,
    target_num,
    3,
    "The number of target words of each MwCAS operation.");

ABSL_FLAG(  //
    double,
    write_ratio,
    0.5,
    "A ratio of write (i.e., MwCAS) operations in [0, 1.0].");

ABSL_FLAG(  //
    double,
    skew_parameter,
    1,
    "A skew parameter (based on Zipf's law).");

ABSL_FLAG(  //
    size_t,
    arr_cap,
    1000000,
    "The number of words in an array, each of which occupies a cache line.");

// NOLINTEND(cert-err58-cpp,cppcoreguidelines-avoid-non-const-global-variables,modernize-use-trailing-return-type)

namespace dbgroup::mwcas_bench
{
/*############################################################################*
 * Utility functions
 *############################################################################*/

/**
 * @brief Run a benchmark for a given MwCAS implementation.
 *
 * @tparam Impl A MwCAS implementation.
 * @param target_name The name of a competitor for output.
 */
template <class Impl>
void
RunBenchmark(  //
    const std::string& target_name)
{
  using Target = ::dbgroup::mwcas_bench::Target<Impl>;
  using Benchmarker = ::dbgroup::benchmark::Benchmarker<Target, OperationEngine>;
  using Builder = typename Benchmarker::Builder;

  // reserve thread IDs before constructing garbage collectors
  const auto thread_num = ::dbgroup::benchmark::flags::GetThreadNum();
  const auto arr_cap = absl::GetFlag(FLAGS_arr_cap);
  std::vector<Word> words(arr_cap);
  OperationEngine op_engine{absl::GetFlag(FLAGS_target_num), arr_cap,
                            absl::GetFlag(FLAGS_skew_parameter), absl::GetFlag(FLAGS_write_ratio),
                            ::dbgroup::benchmark::flags::GetRandomSeed()};

  // exclude the array and the operation engine, which are common to competitors, from memory usage
  const auto memory_baseline = ::dbgroup::benchmark::flags::ReadMemoryBaseline();
  Target target{std::move(words), thread_num};
  Builder builder{target, target_name, op_engine};
  ::dbgroup::benchmark::flags::ApplyFlags(builder, memory_baseline);
  const auto bench = builder.Build();
  bench->Run();
}

/**
 * @brief Run benchmarks for the competitors selected by command-line flags.
 *
 */
void
RunWithSelectedImplementation()
{
  if (absl::GetFlag(FLAGS_lf_mwcas)) RunBenchmark<LFMwCAS>("Lock-free MwCAS");
  if (absl::GetFlag(FLAGS_lf_mwcas_weak)) RunBenchmark<LFMwCASWeak>("Lock-free MwCAS Weak");
  if (absl::GetFlag(FLAGS_dlf_mwcas)) RunBenchmark<DLFMwCAS>("Deadlock-free MwCAS");
  if (absl::GetFlag(FLAGS_casn)) RunBenchmark<CASN>("CASN");
  if (absl::GetFlag(FLAGS_aopt)) RunBenchmark<AOPT>("AOPT");
  if (absl::GetFlag(FLAGS_lf_mwcas_no_backoff)) {
    RunBenchmark<LFMwCASNoBackOff>("Lock-free MwCAS without back-off");
  }
  if (absl::GetFlag(FLAGS_casn_no_backoff)) RunBenchmark<CASNNoBackOff>("CASN without back-off");
  if (absl::GetFlag(FLAGS_aopt_no_backoff)) RunBenchmark<AOPTNoBackOff>("AOPT without back-off");
#ifdef MWCAS_BENCH_USE_PMWCAS
  if (absl::GetFlag(FLAGS_pmwcas)) RunBenchmark<PMwCAS>("PMwCAS");
#endif
}

}  // namespace dbgroup::mwcas_bench

/*############################################################################*
 * Main function
 *############################################################################*/

/**
 * @brief Parse command-line flags and run benchmarks for selected competitors.
 *
 * @param argc The number of command-line arguments.
 * @param argv Command-line arguments.
 * @retval 0 if all the benchmarks succeed.
 * @retval 1 otherwise.
 */
auto
main(  //
    int argc,
    char* argv[])  //
    -> int
{
  // parse command line options
  absl::SetProgramUsageMessage("Measure throughput/latency of MwCAS implementations.");
  ::dbgroup::benchmark::flags::AddFlagsToHelp();
  absl::SetFlag(&FLAGS_timeout, ::dbgroup::benchmark::flags::TimeOut{absl::Seconds(10)});
  const auto args = absl::ParseCommandLine(argc, argv);
  ::dbgroup::benchmark::flags::ValidateFlags();
  if (args.size() != 1) {
    std::cerr << "ERROR: positional arguments are not accepted (use --target_num for the number "
                 "of target words).\n";
    return 1;
  }
  if (!::dbgroup::benchmark::ValidateSkewParameter(  //
          "skew_parameter", absl::GetFlag(FLAGS_skew_parameter))
      || !::dbgroup::benchmark::ValidateProbability(  //
          "write_ratio", absl::GetFlag(FLAGS_write_ratio))
      || !::dbgroup::benchmark::ValidatePositiveValue(  //
          "target_num", absl::GetFlag(FLAGS_target_num))
      || !::dbgroup::benchmark::ValidatePositiveValue(  //
          "arr_cap", absl::GetFlag(FLAGS_arr_cap))) {
    return 1;
  }
  constexpr auto kMaxTargetNum = ::dbgroup::atomic::mwcas::kMwCASCapacity;
  if (absl::GetFlag(FLAGS_target_num) > kMaxTargetNum) {
    std::cerr << "ERROR: target_num must be at most " << kMaxTargetNum
              << " (see MWCAS_BENCH_MAX_TARGET_NUM in CMake).\n";
    return 1;
  }

  // run benchmark for each implementation
  try {
    ::dbgroup::mwcas_bench::RunWithSelectedImplementation();
  } catch (const std::exception& e) {
    std::cerr << "ERROR: " << e.what() << "\n";
    return 1;
  }

  return 0;
}
