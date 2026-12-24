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
#include "dbgroup/mwcas_benchmark/target.hpp"

// C++ standard libraries
#include <concepts>
#include <cstddef>
#include <cstdint>

// our libraries
#include <dbgroup/benchmark/utility.hpp>
#include <dbgroup/constants.hpp>

namespace dbgroup::mwcas_bench
{
/*############################################################################*
 * Public APIs
 *############################################################################*/

template <class Competitor>
auto
Target<Competitor>::Read(  //
    const size_t pos)      //
    -> uint64_t
{
  auto* const addr = &(words_[pos].val);
  uint64_t val{};
  if constexpr (std::same_as<Competitor, DLFMwCAS>) {
    val = DLFMwCAS::Read<uint64_t>(addr, kRelaxed);
  } else {
    const auto guard = Competitor::CreateEpochGuard();
    if constexpr (std::same_as<Competitor, LFMwCASWeak>) {
      val = LFMwCASWeak::Read<uint64_t>(addr, kRelaxed).first;
    } else {
      val = Competitor::template Read<uint64_t>(addr, kRelaxed);
    }
  }
  ::dbgroup::benchmark::DoNotOptimize(val);
  return val;
}

/*############################################################################*
 * Internal utilities
 *############################################################################*/

template <class Competitor>
void
Target<Competitor>::MwCAS(  //
    const Operation& positions)
{
  while (true) {
    const auto guard = Competitor::CreateEpochGuard();
    auto* const desc = Competitor::GetDescriptor();
    for (const auto pos : positions) {
      auto* const addr = &(words_[pos].val);
      if constexpr (std::same_as<Competitor, LFMwCASWeak>) {
        // expected values must include versions
        const auto [old_val, word] = LFMwCASWeak::Read<uint64_t>(addr, kRelaxed);
        desc->AddMwCASTarget(addr, word, old_val + 1, kRelaxed);
      } else {
        const auto old_val = Competitor::template Read<uint64_t>(addr, kRelaxed);
        desc->AddMwCASTarget(addr, old_val, old_val + 1, kRelaxed);
      }
    }
    if (desc->MwCAS()) return;
  }
}

template <>
void
Target<DLFMwCAS>::MwCAS(  //
    const Operation& positions)
{
  while (true) {
    DLFMwCAS desc{};
    for (const auto pos : positions) {
      auto* const addr = &(words_[pos].val);
      const auto old_val = DLFMwCAS::Read<uint64_t>(addr, kRelaxed);
      desc.AddMwCASTarget(addr, old_val, old_val + 1, kRelaxed);
    }
    if (desc.MwCAS()) return;
  }
}

/*############################################################################*
 * Specializations for microsoft/pmwcas
 *############################################################################*/

#ifdef MWCAS_BENCH_USE_PMWCAS
namespace
{
/// @brief The type of words managed by microsoft/pmwcas.
using PMwCASField = ::pmwcas::MwcTargetField<uint64_t>;

}  // namespace

template <>
auto
Target<PMwCAS>::Read(  //
    const size_t pos)  //
    -> uint64_t
{
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): required by the library
  auto* const field = reinterpret_cast<PMwCASField*>(&(words_[pos].val));
  auto* const epoch = desc_pool_->GetEpoch();
  epoch->Protect();
  uint64_t val = field->GetValueProtected();
  epoch->Unprotect();
  ::dbgroup::benchmark::DoNotOptimize(val);
  return val;
}

template <>
void
Target<PMwCAS>::MwCAS(  //
    const Operation& positions)
{
  auto* const epoch = desc_pool_->GetEpoch();
  while (true) {
    auto* const desc = desc_pool_->AllocateDescriptor();
    epoch->Protect();
    for (const auto pos : positions) {
      auto* const addr = &(words_[pos].val);
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): required by the library
      const uint64_t old_val = reinterpret_cast<PMwCASField*>(addr)->GetValueProtected();
      desc->AddEntry(addr, old_val, old_val + 1);
    }
    const auto succeeded = desc->MwCAS();
    epoch->Unprotect();
    if (succeeded) return;
  }
}
#endif

/*############################################################################*
 * Explicit instantiation definitions
 *############################################################################*/

template class Target<DLFMwCAS>;
template class Target<CASN>;
template class Target<AOPT>;
template class Target<LFMwCAS>;
template class Target<LFMwCASWeak>;
template class Target<CASNNoBackOff>;
template class Target<AOPTNoBackOff>;
template class Target<LFMwCASNoBackOff>;
#ifdef MWCAS_BENCH_USE_PMWCAS
template class Target<PMwCAS>;
#endif

}  // namespace dbgroup::mwcas_bench
