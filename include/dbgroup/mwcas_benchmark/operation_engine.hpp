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

#ifndef DBGROUP_MWCAS_BENCHMARK_OPERATION_ENGINE_HPP_
#define DBGROUP_MWCAS_BENCHMARK_OPERATION_ENGINE_HPP_

// C++ standard libraries
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

// our libraries
#include <dbgroup/random/permutation.hpp>
#include <dbgroup/random/ratio_selector.hpp>
#include <dbgroup/random/splitmix64.hpp>
#include <dbgroup/random/zipf.hpp>

namespace dbgroup::mwcas_bench
{
/**
 * @brief A class for generating benchmark operations.
 *
 * Each operation reads a word or swaps multiple words, which are chosen
 * according to Zipf's law. Frequently accessed words are scattered over an
 * array by a pseudo-random permutation.
 *
 * @note Our benchmark template requires this class.
 */
class OperationEngine
{
  /*##########################################################################*
   * Internal type aliases
   *##########################################################################*/

  /// @brief A distribution for choosing target words.
  using Zipf = ::dbgroup::random::ApproxZipfDistribution<size_t>;

  /// @brief A random value generator.
  using Rand = ::dbgroup::random::SplitMix64;

  /// @brief A permutation for scattering frequently accessed words.
  using Permutation = ::dbgroup::random::Permutation<size_t>;

 public:
  /*##########################################################################*
   * Public types
   *##########################################################################*/

  /**
   * @brief An enumeration for representing target operations.
   *
   * @note Our benchmark template requires this type.
   */
  enum OPType : uint8_t {
    kRead = 0,
    kMCAS,
    kTotalNum,  /// @note This element is mandatory.
  };

  /**
   * @brief A class for representing operation details (i.e., the positions of
   * target words).
   *
   * MwCAS operations use all the positions, which are unique and in ascending
   * order. Read operations have only one position.
   *
   * @note Our benchmark template requires this type.
   */
  using Operation = std::vector<size_t>;

  /**
   * @brief A class for iterating an operation queue.
   *
   * @note Our benchmark template requires this type.
   */
  class OPIter
  {
   public:
    /*########################################################################*
     * Public constructors and assignment operators
     *########################################################################*/

    /**
     * @param target_num The number of target words of each MwCAS operation.
     * @param arr_cap The number of words in an array.
     * @param zipf A distribution for choosing target words.
     * @param permutation A permutation for scattering target words.
     * @param op_selector A selector of operation types.
     * @param rand_seed A random seed.
     */
    OPIter(  //
        size_t target_num,
        size_t arr_cap,
        const Zipf& zipf,
        const Permutation& permutation,
        ::dbgroup::random::RatioSelector<OPType> op_selector,
        size_t rand_seed);

    OPIter(const OPIter&) = delete;
    OPIter(OPIter&&) noexcept = default;

    auto operator=(const OPIter& obj) -> OPIter& = delete;
    auto operator=(OPIter&&) noexcept -> OPIter& = default;

    /*########################################################################*
     * Public destructors
     *########################################################################*/

    ~OPIter() = default;

    /*########################################################################*
     * Public APIs
     *########################################################################*/

    /**
     * @retval true always because this iterator generates operations endlessly.
     * @note Our benchmark template requires this operator.
     */
    [[nodiscard]]
    constexpr explicit
    operator bool() const
    {
      return true;
    }

    /**
     * @retval 1st: The current operation type.
     * @retval 2nd: The positions of target words.
     * @note Our benchmark template requires this operator.
     */
    [[nodiscard]]
    auto
    operator*() const  //
        -> std::pair<OPType, Operation>
    {
      return {type_, positions_};
    }

    /**
     * @brief Advance this iterator.
     *
     * @return Oneself.
     * @note Our benchmark template requires this operator.
     */
    auto operator++()  //
        -> OPIter&;

   private:
    /*########################################################################*
     * Internal member variables
     *########################################################################*/

    /// @brief The number of target words of each MwCAS operation.
    size_t target_num_{};

    /// @brief The number of words in an array.
    size_t arr_cap_{};

    /// @brief A distribution for choosing target words.
    Zipf zipf_{};

    /// @brief A permutation for scattering target words.
    Permutation permutation_{};

    /// @brief A selector of operation types.
    ::dbgroup::random::RatioSelector<OPType> op_selector_;

    /// @brief A random value generator.
    Rand rand_{};

    /// @brief The positions of target words.
    Operation positions_{};

    /// @brief An operation type to be executed.
    OPType type_{};
  };

  /*##########################################################################*
   * Public constructors and assignment operators
   *##########################################################################*/

  /**
   * @param target_num The number of target words of each MwCAS operation.
   * @param arr_cap The number of words in an array.
   * @param skew_param A skew parameter of Zipf distributions.
   * @param write_ratio A ratio of write (i.e., MwCAS) operations.
   * @param rand_seed A random seed for scattering target words.
   * @throw std::invalid_argument if `target_num` is zero or exceeds `arr_cap`.
   */
  OperationEngine(  //
      size_t target_num,
      size_t arr_cap,
      double skew_param,
      double write_ratio,
      size_t rand_seed);

  OperationEngine(const OperationEngine&) = default;
  OperationEngine(OperationEngine&&) = default;

  auto operator=(const OperationEngine& obj) -> OperationEngine& = default;
  auto operator=(OperationEngine&&) -> OperationEngine& = default;

  /*##########################################################################*
   * Public destructors
   *##########################################################################*/

  ~OperationEngine() = default;

  /*##########################################################################*
   * Public APIs
   *##########################################################################*/

  /**
   * @param e An operation type.
   * @return The type name for output.
   * @note Our benchmark template requires this function.
   */
  static constexpr auto
  EnumToString(        //
      const OPType e)  //
      -> std::string_view
  {
    switch (e) {
      case kRead:
        return "Read";
      case kMCAS:
        return "MCAS";
      default:
        throw std::runtime_error{"Found the unknown operation type."};
    }
  }

  /**
   * @param thread_id A unique thread ID.
   * @param rand_seed A random seed.
   * @return An iterator for generating operations.
   * @note Our benchmark template requires this function.
   */
  [[nodiscard]]
  auto
  GetOPIter(  //
      [[maybe_unused]] const size_t thread_id,
      const size_t rand_seed) const  //
      -> OPIter
  {
    return OPIter{target_num_, arr_cap_, zipf_, permutation_, op_selector_, rand_seed};
  }

 private:
  /*##########################################################################*
   * Internal member variables
   *##########################################################################*/

  /// @brief The number of target words of each MwCAS operation.
  size_t target_num_{};

  /// @brief The number of words in an array.
  size_t arr_cap_{};

  /// @brief A distribution for choosing target words.
  Zipf zipf_{};

  /// @brief A permutation for scattering target words.
  Permutation permutation_{};

  /// @brief A selector of operation types according to the write ratio.
  ::dbgroup::random::RatioSelector<OPType> op_selector_;
};

}  // namespace dbgroup::mwcas_bench

#endif  // DBGROUP_MWCAS_BENCHMARK_OPERATION_ENGINE_HPP_
