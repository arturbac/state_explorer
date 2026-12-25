#pragma once

#include <state_explorer/detail/explorer.hpp>
#include <state_explorer/errors.h>
#include <state_explorer/report.h>
#include <algorithm>
#include <concepts>
#include <new>
#include <type_traits>

namespace state_explorer
  {
namespace detail
  {
  /// A rule without `holds` would check nothing.
  template<concepts::model model_type>
  [[nodiscard]]
  auto has_complete_rules(model_type const & model) -> bool
    {
    using state_t = model_type::state_t;
    using step_rule_type = step_rule_t<state_t, typename model_type::event_t, typename model_type::outcome_t>;

    if(not std::ranges::all_of(
         model.state_rules, [](state_rule_t<state_t> const & rule) -> bool { return rule.holds != nullptr; }
       ))
      return false;
    if constexpr(std::same_as<std::remove_cvref_t<decltype(model.step_rules)>, no_step_rules_t>)
      return true;
    else
      return std::ranges::all_of(
        model.step_rules, [](step_rule_type const & rule) -> bool { return rule.holds != nullptr; }
      );
    }
  }  // namespace detail

/// Visits the states of the model breadth-first, so the first violation found has the shortest sequence of events.
/// Not noexcept: an exception of the model goes to the caller, except std::bad_alloc.
template<concepts::model model_type>
[[nodiscard]]
auto explore(model_type const & model, limits_t limits) -> expected_ec<report_t<model_type>>
  {
  if(limits.max_states == 0U)
    return simple_enum::make_unexpected_ec(exploration_error_e::invalid_limits);
  if(not detail::has_complete_rules(model))
    return simple_enum::make_unexpected_ec(exploration_error_e::invalid_rule);
  try
    {
    return detail::explorer_t<model_type>{model, limits}.run();
    }
  catch(std::bad_alloc const &)
    {
    // The set of visited states outgrew the memory. The error goes to the caller and is not a result.
    return simple_enum::make_unexpected_ec(exploration_error_e::out_of_memory);
    }
  }
  }  // namespace state_explorer
