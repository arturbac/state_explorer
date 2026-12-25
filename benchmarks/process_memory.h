#pragma once

#include <state_explorer/errors.h>
#include <cstddef>

namespace benchmark
  {
/// The largest resident memory of this process so far, in bytes. Not `getrusage`: its value survives `exec`, so it can
/// be the memory of the parent. std::bad_alloc goes to the caller.
[[nodiscard]]
auto peak_memory() -> state_explorer::expected_ec<std::size_t>;
  }  // namespace benchmark
