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

// the corresponding header
#include "dbgroup/mwcas_benchmark/operation_engine.hpp"

// C++ standard libraries
#include <algorithm>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

// external libraries
#include <gtest/gtest.h>

namespace dbgroup::mwcas_bench::test
{
/*############################################################################*
 * Global constants
 *############################################################################*/

/// @brief A random seed for generating operations.
constexpr size_t kRandomSeed = 20;

/// @brief The number of target words of each MwCAS operation.
constexpr size_t kTargetNum = 8;

/// @brief The number of words in an array.
constexpr size_t kArrayCapacity = 1000;

/// @brief The number of operations generated in each test.
constexpr size_t kOpNum = 100'000;

/// @brief A skew parameter of Zipf distributions.
constexpr double kSkew = 1.0;

/*############################################################################*
 * Type aliases
 *############################################################################*/

using OPType = OperationEngine::OPType;
using Operation = OperationEngine::Operation;

/*############################################################################*
 * Utility functions
 *############################################################################*/

/**
 * @param engine An operation engine.
 * @param rand_seed A random seed.
 * @return Generated operation types and the positions of target words.
 */
auto
Generate(  //
    const OperationEngine& engine,
    const size_t rand_seed = kRandomSeed)  //
    -> std::vector<std::pair<OPType, Operation>>
{
  std::vector<std::pair<OPType, Operation>> ops{};
  ops.reserve(kOpNum);
  auto iter = engine.GetOPIter(0, rand_seed);
  for (size_t i = 0; i < kOpNum && iter; ++i, ++iter) {
    ops.emplace_back(*iter);
  }
  return ops;
}

/**
 * @param ops Generated operations.
 * @return The number of read operations.
 */
auto
CountReads(                                                //
    const std::vector<std::pair<OPType, Operation>>& ops)  //
    -> size_t
{
  return static_cast<size_t>(
      std::ranges::count(ops, OPType::kRead, &std::pair<OPType, Operation>::first));
}

/**
 * @param op A generated operation.
 * @param arr_cap The number of words in an array.
 * @retval true if the operation is MwCAS with unique and sorted positions.
 * @retval false otherwise.
 */
auto
IsValidMwCAS(  //
    const std::pair<OPType, Operation>& op,
    const size_t arr_cap)  //
    -> bool
{
  const auto& [type, positions] = op;
  return type == OPType::kMCAS && positions.size() == kTargetNum
         && std::ranges::adjacent_find(positions, std::greater_equal{}) == positions.end()
         && positions.back() < arr_cap;
}

/*############################################################################*
 * Unit test definitions
 *############################################################################*/

TEST(  //
    OperationEngineTest,
    EnumToStringReturnsOperationNames)
{
  EXPECT_EQ(OperationEngine::EnumToString(OPType::kRead), "Read");
  EXPECT_EQ(OperationEngine::EnumToString(OPType::kMCAS), "MCAS");
}

TEST(  //
    OperationEngineTest,
    MwCASTargetsAreUniqueAndSortedWithinArray)
{
  // the smallest array requires all the words for each operation
  for (const auto arr_cap : {kTargetNum, kTargetNum + 1, kArrayCapacity}) {
    for (const auto skew : {0.0, kSkew, 2.0}) {
      const OperationEngine engine{kTargetNum, arr_cap, skew, 1.0, kRandomSeed};
      EXPECT_TRUE(std::ranges::all_of(Generate(engine),
                                      [&](const auto& op) { return IsValidMwCAS(op, arr_cap); }));
    }
  }
}

TEST(  //
    OperationEngineTest,
    ReadsHaveSinglePositionWithinArray)
{
  const OperationEngine engine{kTargetNum, kArrayCapacity, kSkew, 0.0, kRandomSeed};
  for (const auto& [type, positions] : Generate(engine)) {
    ASSERT_EQ(type, OPType::kRead);
    ASSERT_EQ(positions.size(), 1);
    ASSERT_LT(positions.front(), kArrayCapacity);
  }
}

TEST(  //
    OperationEngineTest,
    UniformDistributionCoversAllWords)
{
  const OperationEngine engine{1, kArrayCapacity, 0.0, 0.5, kRandomSeed};
  std::vector<size_t> counts(kArrayCapacity, 0);
  for (const auto& [type, positions] : Generate(engine)) {
    ++counts[positions.front()];
  }
  for (const auto cnt : counts) {
    EXPECT_GT(cnt, 0);
  }
}

TEST(  //
    OperationEngineTest,
    WriteRatioFollowsGivenValue)
{
  constexpr double kTolerance = 0.01;
  for (const auto write_ratio : {0.0, 0.3, 1.0}) {
    const OperationEngine engine{kTargetNum, kArrayCapacity, kSkew, write_ratio, kRandomSeed};
    const auto read_ratio = static_cast<double>(CountReads(Generate(engine))) / kOpNum;
    EXPECT_NEAR(1.0 - read_ratio, write_ratio, kTolerance);
  }
}

TEST(  //
    OperationEngineTest,
    SameSeedsGenerateSameOperations)
{
  const OperationEngine engine{kTargetNum, kArrayCapacity, kSkew, 0.5, kRandomSeed};
  EXPECT_EQ(Generate(engine), Generate(engine));
  EXPECT_NE(Generate(engine, kRandomSeed), Generate(engine, kRandomSeed + 1));
}

TEST(  //
    OperationEngineTest,
    InvalidTargetNumThrowsException)
{
  EXPECT_THROW((OperationEngine{0, kArrayCapacity, kSkew, 1.0, kRandomSeed}),
               std::invalid_argument);
  EXPECT_THROW((OperationEngine{kTargetNum, kTargetNum - 1, kSkew, 1.0, kRandomSeed}),
               std::invalid_argument);
}

}  // namespace dbgroup::mwcas_bench::test
