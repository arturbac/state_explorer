#pragma once

#include <state_explorer/comparison.h>
#include <optional>
#include <ranges>
#include <span>
#include <vector>

namespace state_explorer::detail
  {
/// Runs the steps of the model on a new subject and compares the initial observation, then the outcome and the
/// observation after every step.
/// Not noexcept: exceptions of the model, of the subject and std::bad_alloc go to the public function of compare.hpp.
template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
[[nodiscard]]
auto first_difference(
  model_type const & model,
  maker_type const & make_subject,
  typename model_type::state_t const & initial_state,
  std::span<typename trace_t<model_type>::step_t const> steps
) -> std::optional<difference_t<model_type>>
  {
  auto subject{make_subject(initial_state)};
  if(auto const expected{model.observe(initial_state)}, actual{subject.observe()}; not(expected == actual))
    return difference_t<model_type>{
      .trace = {.steps = {}, .initial_state = initial_state},
      .values = observation_values_t<model_type>{.model = expected, .code = actual}
    };

  for(auto const & [number, step]: std::views::enumerate(steps))
    {
    auto const trace_to_here{
      [&] -> trace_t<model_type>
      {
        return {
          .steps = steps | std::views::take(number + 1) | std::ranges::to<std::vector>(), .initial_state = initial_state
        };
      }
    };
    if(auto const actual{subject.apply(step.event)}; not(step.outcome == actual))
      return difference_t<model_type>{
        .trace = trace_to_here(), .values = outcome_values_t<model_type>{.model = step.outcome, .code = actual}
      };
    if(auto const expected{model.observe(step.state)}, actual{subject.observe()}; not(expected == actual))
      return difference_t<model_type>{
        .trace = trace_to_here(), .values = observation_values_t<model_type>{.model = expected, .code = actual}
      };
    }
  return std::nullopt;
  }
  }  // namespace state_explorer::detail
