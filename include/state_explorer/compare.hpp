#pragma once

#include <state_explorer/comparison.h>
#include <state_explorer/detail/path_comparison.hpp>
#include <state_explorer/detail/transition_comparison.hpp>
#include <state_explorer/errors.h>
#include <new>

namespace state_explorer
  {
/// Compares every transition of the model within the limits with the code: a new subject, the shortest way to the
/// state, then the transition. The first difference found has the smallest length. A defect of the code that depends on
/// the way to a state can stay unseen; `compare_paths` looks for it. The rules of the model are not checked here. Not
/// noexcept: an exception of the model or of the subject goes to the caller, except std::bad_alloc.
template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
[[nodiscard]]
auto compare_transitions(model_type const & model, maker_type const & make_subject, limits_t limits)
  -> expected_ec<comparison_report_t<model_type>>
  {
  if(limits.max_states == 0U)
    return simple_enum::make_unexpected_ec(exploration_error_e::invalid_limits);
  try
    {
    return detail::transition_comparison_t<model_type, maker_type>{model, make_subject, limits}.run();
    }
  catch(std::bad_alloc const &)
    {
    // Neither a match nor a difference: the error goes to the caller.
    return simple_enum::make_unexpected_ec(exploration_error_e::out_of_memory);
    }
  }

/// Compares every path of the model up to `max_length` with the code; every path gets a new subject. The first
/// difference found has the smallest length. The rules of the model are not checked here, `explore` does it.
/// Not noexcept: an exception of the model or of the subject goes to the caller, except std::bad_alloc.
template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
[[nodiscard]]
auto compare_paths(model_type const & model, maker_type const & make_subject, path_limits_t limits)
  -> expected_ec<comparison_report_t<model_type>>
  {
  if(limits.max_length == 0U or limits.max_paths == 0U)
    return simple_enum::make_unexpected_ec(exploration_error_e::invalid_limits);
  try
    {
    return detail::path_comparison_t<model_type, maker_type>{model, make_subject, limits}.run();
    }
  catch(std::bad_alloc const &)
    {
    // Neither a match nor a difference: the error goes to the caller.
    return simple_enum::make_unexpected_ec(exploration_error_e::out_of_memory);
    }
  }
  }  // namespace state_explorer
