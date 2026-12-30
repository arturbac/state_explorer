#pragma once

#include <state_explorer/comparison.h>
#include <state_explorer/detail/events_of.hpp>
#include <state_explorer/detail/first_difference.hpp>
#include <state_explorer/detail/state_search.hpp>
#include <state_explorer/errors.h>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <utility>

namespace state_explorer::detail
  {
/// Compares every transition of the model with the code, each one after the shortest way to its state. A hidden state
/// of the code that depends on the way is not seen here; `path_comparison_t` finds it. Exceptions of the model, of the
/// subject and std::bad_alloc go to `compare_transitions`. `number_type` as in `state_search_t`.
template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type = uint32_t>
class transition_comparison_t
  {
public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;
  using result_t = expected_ec<comparison_report_t<model_type>>;

private:
  using search_t = state_search_t<model_type, number_type>;

  model_type const * model_;
  maker_type const * make_subject_;
  search_t search_;
  std::optional<difference_t<model_type>> difference_;
  std::size_t compared_{};
  std::size_t longest_{};

public:
  transition_comparison_t(
    model_type const & model [[clang::lifetimebound]],
    maker_type const & make_subject [[clang::lifetimebound]]
    ,
    limits_t limits
  );
  transition_comparison_t(transition_comparison_t const &) = delete;
  transition_comparison_t(transition_comparison_t &&) = delete;
  auto operator=(transition_comparison_t const &) -> transition_comparison_t & = delete;
  auto operator=(transition_comparison_t &&) -> transition_comparison_t & = delete;
  ~transition_comparison_t() = default;

  /// Called once.
  [[nodiscard]]
  auto run() -> result_t;

private:
  // The functions below return false when the comparison ends.
  [[nodiscard]]
  auto compare_initial(state_t const & initial_state) -> bool;
  [[nodiscard]]
  auto expand(number_type number) -> bool;
  [[nodiscard]]
  auto compare_transition(number_type number, event_t const & event) -> bool;

  [[nodiscard]]
  auto take_report() -> comparison_report_t<model_type>;
  };

template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type>
transition_comparison_t<model_type, maker_type, number_type>::transition_comparison_t(
  model_type const & model, maker_type const & make_subject, limits_t limits
) :
    model_{&model},
    make_subject_{&make_subject},
    search_{limits}
  {
  }

template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type>
auto transition_comparison_t<model_type, maker_type, number_type>::run() -> result_t
  {
  bool go_on{std::ranges::all_of(
    model_->initial_states(), [this](state_t const & state) -> bool { return compare_initial(state); }
  )};
  if(go_on and search_.states() == 0U)
    return simple_enum::make_unexpected_ec(exploration_error_e::no_initial_states);

  while(go_on)
    {
    auto const number{search_.next()};
    if(not number.has_value())
      break;
    go_on = expand(*number);
    }
  if(search_.is_out_of_numbers()) [[unlikely]]
    return simple_enum::make_unexpected_ec(exploration_error_e::too_many_states);
  return take_report();
  }

template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type>
auto transition_comparison_t<model_type, maker_type, number_type>::compare_initial(state_t const & initial_state)
  -> bool
  {
  auto subject{(*make_subject_)(initial_state)};
  difference_ = initial_difference(*model_, subject, initial_state);
  return not difference_.has_value() and goes_on(search_.visit_initial(initial_state));
  }

template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type>
auto transition_comparison_t<model_type, maker_type, number_type>::expand(number_type number) -> bool
  {
  return std::ranges::all_of(
    events_of(*model_, search_.state_of(number)),
    [this, number](event_t const & event) -> bool { return compare_transition(number, event); }
  );
  }

template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type>
auto transition_comparison_t<model_type, maker_type, number_type>::compare_transition(
  number_type number, event_t const & event
) -> bool
  {
  trace_t<model_type> const trace{search_.trace_to(*model_, number, event)};
  difference_ = first_difference(*model_, *make_subject_, trace.initial_state, trace.steps);
  if(difference_.has_value())
    return false;
  ++compared_;
  longest_ = trace.steps.size();
  return goes_on(search_.visit(trace.steps.back().state, event));
  }

template<
  concepts::observed_model model_type,
  concepts::subject_maker_for<model_type> maker_type,
  std::unsigned_integral number_type>
auto transition_comparison_t<model_type, maker_type, number_type>::take_report() -> comparison_report_t<model_type>
  {
  bool const different{difference_.has_value()};
  return {
    .difference = std::move(difference_),
    .limit = different ? std::nullopt : search_.limit(),
    .compared = compared_,
    .longest = longest_,
    .unit = unit_e::transitions,
    .verdict = verdict_of(different, search_.limit().has_value())
  };
  }
  }  // namespace state_explorer::detail
