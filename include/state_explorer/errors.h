#pragma once

#include <simple_enum/generic_error_category.hpp>
#include <simple_enum/std_format.hpp>
#include <cstdint>

namespace state_explorer
  {
/// Reasons why no result exists. None of them means that a model was checked.
enum struct exploration_error_e : uint8_t
  {
  invalid_limits = 1,
  no_initial_states,
  out_of_memory,
  invalid_rule,
  /// The states of a search have numbers of 32 bits; the model has more states than numbers.
  too_many_states
  };

consteval auto adl_enum_bounds(exploration_error_e)
  { return simple_enum::adl_info{exploration_error_e::invalid_limits, exploration_error_e::too_many_states, true}; }

using simple_enum::expected_ec;
  }  // namespace state_explorer

extern template class simple_enum::generic_error_category<state_explorer::exploration_error_e>;
