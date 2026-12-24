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

#ifndef DBGROUP_MWCAS_BENCHMARK_TARGET_HPP_
#define DBGROUP_MWCAS_BENCHMARK_TARGET_HPP_

// C++ standard libraries
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
#ifdef MWCAS_BENCH_USE_PMWCAS
#include <concepts>
#include <memory>
#endif

// external libraries
#ifdef MWCAS_BENCH_USE_PMWCAS
#include <mwcas/mwcas.h>
#include <pmwcas.h>
#endif

// our libraries
#include <dbgroup/atomic/mwcas/deadlock_free/mwcas_descriptor.hpp>
#include <dbgroup/atomic/mwcas/lock_free/aopt_descriptor.hpp>
#include <dbgroup/atomic/mwcas/lock_free/casn_descriptor.hpp>
#include <dbgroup/atomic/mwcas/lock_free/mwcas_descriptor.hpp>
#include <dbgroup/atomic/mwcas/lock_free/mwcas_descriptor_weak.hpp>
#include <dbgroup/atomic/mwcas_no_backoff/lock_free/aopt_descriptor.hpp>
#include <dbgroup/atomic/mwcas_no_backoff/lock_free/casn_descriptor.hpp>
#include <dbgroup/atomic/mwcas_no_backoff/lock_free/mwcas_descriptor.hpp>
#include <dbgroup/constants.hpp>
#include <dbgroup/memory/utility.hpp>

// local sources
#include "dbgroup/mwcas_benchmark/operation_engine.hpp"

namespace dbgroup::mwcas_bench
{
/*############################################################################*
 * Global type aliases
 *############################################################################*/

/// @brief Deadlock-free MwCAS.
using DLFMwCAS = ::dbgroup::atomic::mwcas::deadlock_free::MwCASDescriptor;

/// @brief The CASN algorithm.
using CASN = ::dbgroup::atomic::mwcas::lock_free::CASNDescriptor;

/// @brief The AOPT algorithm.
using AOPT = ::dbgroup::atomic::mwcas::lock_free::AOPTDescriptor;

/// @brief Lock-free MwCAS.
using LFMwCAS = ::dbgroup::atomic::mwcas::lock_free::MwCASDescriptor;

/// @brief Lock-free MwCAS that embeds versions in words.
using LFMwCASWeak = ::dbgroup::atomic::mwcas::lock_free::MwCASDescriptorWeak;

/// @brief The CASN algorithm without back-off before helping.
using CASNNoBackOff = ::dbgroup::atomic::mwcas_no_backoff::lock_free::CASNDescriptor;

/// @brief The AOPT algorithm without back-off before helping.
using AOPTNoBackOff = ::dbgroup::atomic::mwcas_no_backoff::lock_free::AOPTDescriptor;

/// @brief Lock-free MwCAS without back-off before helping.
using LFMwCASNoBackOff = ::dbgroup::atomic::mwcas_no_backoff::lock_free::MwCASDescriptor;

#ifdef MWCAS_BENCH_USE_PMWCAS
/// @brief The MwCAS implementation of microsoft/pmwcas.
using PMwCAS = ::pmwcas::DescriptorPool;
#endif

/*############################################################################*
 * Concepts
 *############################################################################*/

/**
 * @brief A concept for representing competitors with their own garbage
 * collectors.
 *
 * @tparam T A target class.
 */
template <class T>
concept GarbageCollected = requires(size_t gc_interval, size_t gc_thread_num) {
  T::StartGC(gc_interval, gc_thread_num);
  T::StopGC();
};

/*############################################################################*
 * Class definitions
 *############################################################################*/

/**
 * @brief A struct for placing each word in its own cache line.
 *
 */
struct alignas(kCacheLineSize) Word {
  /// @brief The value of a word.
  uint64_t val{};
};

/**
 * @brief A class for representing a benchmark target.
 *
 * This class holds an array of words, each of which occupies a cache line.
 * Workers read a word or increment multiple words atomically.
 *
 * @tparam Competitor A benchmark competitor.
 * @note Our benchmark template requires this type.
 */
template <class Competitor>
class Target
{
 public:
  /*##########################################################################*
   * Public type aliases
   *##########################################################################*/

  /// @brief The type of operations.
  using OPType = OperationEngine::OPType;

  /// @brief The type of operation arguments (i.e., the positions of words).
  using Operation = OperationEngine::Operation;

  /*##########################################################################*
   * Public constructors and assignment operators
   *##########################################################################*/

  /**
   * @param words An array of target words.
   * @param thread_num The number of worker threads.
   * @note Reserve thread IDs for workers before calling this constructor because
   * garbage collectors allocate their fields for each thread ID.
   */
  Target(  //
      std::vector<Word> words,
      [[maybe_unused]] const size_t thread_num)
      : words_{std::move(words)}
  {
    if constexpr (GarbageCollected<Competitor>) {
      Competitor::StartGC(::dbgroup::memory::kDefaultGCTime, 1 + thread_num / kWorkersPerCleaner);
    }
#ifdef MWCAS_BENCH_USE_PMWCAS
    if constexpr (std::same_as<Competitor, PMwCAS>) {
      constexpr uint32_t kDescNumPerThread = 1024;
      ::pmwcas::InitLibrary(  //
          ::pmwcas::DefaultAllocator::Create, ::pmwcas::DefaultAllocator::Destroy,
          ::pmwcas::LinuxEnvironment::Create, ::pmwcas::LinuxEnvironment::Destroy);
      const auto partition_num = static_cast<uint32_t>(thread_num);
      desc_pool_ = std::make_unique<PMwCAS>(partition_num * kDescNumPerThread, partition_num);
    }
#endif
  }

  Target(const Target&) = delete;
  Target(Target&&) = delete;

  auto operator=(const Target& obj) -> Target& = delete;
  auto operator=(Target&&) -> Target& = delete;

  /*##########################################################################*
   * Public destructors
   *##########################################################################*/

  ~Target()
  {
    if constexpr (GarbageCollected<Competitor>) {
      Competitor::StopGC();
    }
  }

  /*##########################################################################*
   * Public APIs
   *##########################################################################*/

  /**
   * @brief Set up the current thread as a worker.
   *
   * @note Our benchmark template requires this function.
   */
  constexpr void
  SetUpForWorker() const
  {
  }

  /**
   * @brief Preprocess before running benchmark.
   *
   * @note Our benchmark template requires this function.
   */
  constexpr void
  PreProcess() const
  {
  }

  /**
   * @brief Execute operations according to inputs.
   *
   * @param type A desired operation type.
   * @param positions The positions of target words.
   * @return The number of executions.
   * @note Our benchmark template requires this function.
   */
  auto
  Execute(  //
      const OPType type,
      const Operation& positions)  //
      -> size_t
  {
    if (type == OPType::kRead) {
      Read(positions.front());
    } else {
      MwCAS(positions);
    }
    return 1;
  }

  /**
   * @brief Postprocess after running benchmark.
   *
   * @note Our benchmark template requires this function.
   */
  constexpr void
  PostProcess() const
  {
  }

  /**
   * @brief Tear the current thread down as the worker.
   *
   * @note Our benchmark template requires this function.
   */
  constexpr void
  TearDownForWorker() const
  {
  }

  /**
   * @brief Read a word by the algorithm of the competitor.
   *
   * @param pos The position of a target word.
   * @return The current value of the word.
   */
  auto Read(       //
      size_t pos)  //
      -> uint64_t;

 private:
  /*##########################################################################*
   * Internal constants
   *##########################################################################*/

  /// @brief The number of workers for each cleaner thread of garbage collectors.
  static constexpr size_t kWorkersPerCleaner = 24;

  /*##########################################################################*
   * Internal utilities
   *##########################################################################*/

  /**
   * @brief Increment words atomically, retrying until it succeeds.
   *
   * @param positions The positions of target words.
   */
  void MwCAS(  //
      const Operation& positions);

  /*##########################################################################*
   * Internal member variables
   *##########################################################################*/

  /// @brief Target words.
  std::vector<Word> words_{};

#ifdef MWCAS_BENCH_USE_PMWCAS
  /// @brief The pool of descriptors for microsoft/pmwcas.
  std::unique_ptr<PMwCAS> desc_pool_{};
#endif
};

}  // namespace dbgroup::mwcas_bench

#endif  // DBGROUP_MWCAS_BENCHMARK_TARGET_HPP_
