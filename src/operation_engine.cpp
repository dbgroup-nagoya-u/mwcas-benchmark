/*
 * Copyright 2024 Database Group, Nagoya University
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
#include <stdexcept>
#include <utility>

// our libraries
#include <dbgroup/random/ratio_selector.hpp>

namespace dbgroup::mwcas_bench
{
namespace
{
/*############################################################################*
 * Local utilities
 *############################################################################*/

/**
 * @param target_num The number of target words of each MwCAS operation.
 * @param arr_cap The number of words in an array.
 * @return The given number of target words.
 * @throw std::invalid_argument if unique target words cannot be selected.
 */
auto
CheckTargetNum(  //
    const size_t target_num,
    const size_t arr_cap)  //
    -> size_t
{
  if (target_num == 0 || target_num > arr_cap) {
    throw std::invalid_argument{"The number of target words must be in [1, array capacity]."};
  }
  return target_num;
}

}  // namespace

/*############################################################################*
 * OperationEngine
 *############################################################################*/

OperationEngine::OperationEngine(  //
    const size_t target_num,
    const size_t arr_cap,
    const double skew_param,
    const double write_ratio,
    const size_t rand_seed)
    : target_num_{CheckTargetNum(target_num, arr_cap)}
    , arr_cap_{arr_cap}
    , zipf_{0UL, arr_cap - 1UL, skew_param}
    , permutation_{0UL, arr_cap - 1UL, rand_seed}
    , op_selector_{{{kRead, 1.0 - write_ratio}, {kMCAS, write_ratio}}}
{
}

/*############################################################################*
 * OperationEngine::OPIter
 *############################################################################*/

OperationEngine::OPIter::OPIter(  //
    const size_t target_num,
    const size_t arr_cap,
    const Zipf& zipf,
    const Permutation& permutation,
    ::dbgroup::random::RatioSelector<OPType> op_selector,
    const size_t rand_seed)
    : target_num_{target_num}
    , arr_cap_{arr_cap}
    , zipf_{zipf}
    , permutation_{permutation}
    , op_selector_{std::move(op_selector)}
    , rand_{rand_seed}
{
  positions_.reserve(target_num);
  ++(*this);
}

auto
OperationEngine::OPIter::operator++()  //
    -> OPIter&
{
  type_ = op_selector_(rand_);
  positions_.clear();
  if (type_ == kRead) {
    // a single target needs neither duplicate checks nor sorting
    positions_.emplace_back(permutation_(zipf_(rand_)));
    return *this;
  }

  // select unique targets
  while (positions_.size() < target_num_) {
    auto pos = zipf_(rand_);
    while (std::ranges::find(positions_, pos) != positions_.end()) {
      pos = (pos + 1) % arr_cap_;  // use the next word instead of the duplicate
    }
    positions_.emplace_back(pos);
  }

  // convert them to actual positions and sort these to prevent deadlocks
  for (auto& pos : positions_) {
    pos = permutation_(pos);
  }
  std::ranges::sort(positions_);
  return *this;
}

}  // namespace dbgroup::mwcas_bench
