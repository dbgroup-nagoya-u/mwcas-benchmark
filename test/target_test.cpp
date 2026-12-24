/*
 * Copyright 2026 Database Group, Nagoya University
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

// the corresponding header
#include "dbgroup/mwcas_benchmark/target.hpp"

// C++ standard libraries
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

// external libraries
#include <gtest/gtest.h>

// local sources
#include "dbgroup/mwcas_benchmark/operation_engine.hpp"

namespace dbgroup::mwcas_bench::test
{
/*############################################################################*
 * Global constants
 *############################################################################*/

/// @brief The number of words in an array.
constexpr size_t kArrayCapacity = 10;

/// @brief The number of worker threads in concurrent tests.
constexpr size_t kThreadNum = 4;

/// @brief The number of operations executed by each worker in concurrent tests.
constexpr size_t kOpNum = 10000;

/*############################################################################*
 * Fixture definitions
 *############################################################################*/

template <class Competitor>
class TargetFixture : public ::testing::Test
{
 protected:
  /*##########################################################################*
   * Type aliases
   *##########################################################################*/

  using Target = ::dbgroup::mwcas_bench::Target<Competitor>;
  using OPType = OperationEngine::OPType;
  using Operation = OperationEngine::Operation;

  /*##########################################################################*
   * Functions for verification
   *##########################################################################*/

  /**
   * @brief Read all the words in a new thread, which exits before garbage
   * collectors stop.
   *
   * @param target A benchmark target.
   * @return The current values of the words.
   */
  static auto
  ReadAll(             //
      Target& target)  //
      -> std::vector<uint64_t>
  {
    std::vector<uint64_t> values{};
    std::thread{[&] {
      for (size_t pos = 0; pos < kArrayCapacity; ++pos) {
        values.emplace_back(target.Read(pos));
      }
    }}.join();
    return values;
  }

  /**
   * @brief Repeat MwCAS and read operations in each worker.
   *
   * @param target A benchmark target.
   * @param positions The positions of target words.
   * @param thread_num The number of workers.
   * @param op_num The number of MwCAS (and read) operations in each worker.
   * @return The total number of executions.
   */
  static auto
  RunWorkers(  //
      Target& target,
      const Operation& positions,
      const size_t thread_num,
      const size_t op_num)  //
      -> size_t
  {
    std::atomic_size_t count{0};
    target.PreProcess();
    std::vector<std::thread> threads{};
    threads.reserve(thread_num);
    for (size_t tid = 0; tid < thread_num; ++tid) {
      threads.emplace_back([&] {
        target.SetUpForWorker();
        for (size_t i = 0; i < op_num; ++i) {
          count += target.Execute(OPType::kMCAS, positions);
          count += target.Execute(OPType::kRead, positions);
        }
        target.TearDownForWorker();
      });
    }
    for (auto& t : threads) {
      t.join();
    }
    target.PostProcess();
    return count;
  }
};

/*############################################################################*
 * Preparation for typed testing
 *############################################################################*/

using Competitors = ::testing::Types<  //
    DLFMwCAS,
    CASN,
    AOPT,
    LFMwCAS,
    CASNNoBackOff,
    AOPTNoBackOff,
    LFMwCASNoBackOff,
#ifdef MWCAS_BENCH_USE_PMWCAS
    PMwCAS,
#endif
    LFMwCASWeak>;
TYPED_TEST_SUITE(TargetFixture, Competitors);

/*############################################################################*
 * Unit test definitions
 *############################################################################*/

TYPED_TEST(  //
    TargetFixture,
    MwCASIncrementsOnlyTargetWords)
{
  typename TestFixture::Target target{std::vector<Word>(kArrayCapacity), 1};
  EXPECT_EQ(TestFixture::RunWorkers(target, {1, 3, 8}, 1, 1), 2);
  EXPECT_EQ(TestFixture::RunWorkers(target, {3}, 1, 1), 2);

  const std::vector<uint64_t> expected{0, 1, 0, 2, 0, 0, 0, 0, 1, 0};
  EXPECT_EQ(TestFixture::ReadAll(target), expected);
}

TYPED_TEST(  //
    TargetFixture,
    ConcurrentMwCASLosesNoIncrements)
{
  constexpr uint64_t kSum = kThreadNum * kOpNum;

  typename TestFixture::Target target{std::vector<Word>(kArrayCapacity), kThreadNum};
  EXPECT_EQ(TestFixture::RunWorkers(target, {0, 4, 9}, kThreadNum, kOpNum), 2 * kSum);

  const std::vector<uint64_t> expected{kSum, 0, 0, 0, kSum, 0, 0, 0, 0, kSum};
  EXPECT_EQ(TestFixture::ReadAll(target), expected);
}

}  // namespace dbgroup::mwcas_bench::test
