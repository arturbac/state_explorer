#pragma once

#include <state_explorer/comparison.h>
#include <state_explorer/detail/events_of.hpp>
#include <state_explorer/detail/first_difference.hpp>
#include <state_explorer/errors.h>
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace state_explorer::detail
  {
/// Compares all paths of the model with the code, from the shortest. Equal states are not joined: the code can have a
/// hidden state that depends on the way.
/// Exceptions of the model, of the subject and std::bad_alloc go to `compare_paths`.
template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
class path_comparison_t
  {
public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;
  using path_t = std::vector<typename trace_t<model_type>::step_t>;
  using result_t = expected_ec<comparison_report_t<model_type>>;

private:
  model_type const * model_;
  maker_type const * make_subject_;
  path_limits_t limits_;
  std::optional<difference_t<model_type>> difference_;
  std::optional<reached_limit_t> limit_;
  std::size_t compared_{};
  std::size_t longest_{};

public:
  path_comparison_t(
    model_type const & model [[clang::lifetimebound]],
    maker_type const & make_subject [[clang::lifetimebound]]
    ,
    path_limits_t limits
  );
  path_comparison_t(path_comparison_t const &) = delete;
  path_comparison_t(path_comparison_t &&) = delete;
  auto operator=(path_comparison_t const &) -> path_comparison_t & = delete;
  auto operator=(path_comparison_t &&) -> path_comparison_t & = delete;
  ~path_comparison_t() = default;

  /// Called once.
  [[nodiscard]]
  auto run() -> result_t;

private:
  // The three functions below return false when the comparison ends.
  [[nodiscard]]
  auto compare_initial(state_t const & initial_state) -> bool;
  /// All paths of exactly this length.
  [[nodiscard]]
  auto compare_length(state_t const & initial_state, std::size_t length) -> bool;
  [[nodiscard]]
  auto compare_path(state_t const & initial_state, path_t const & path) -> bool;

  /// The events possible in the state, the first one at the end.
  [[nodiscard]]
  auto reversed_events(state_t const & state) const -> std::vector<event_t>;
  [[nodiscard]]
  auto take_report() -> comparison_report_t<model_type>;
  };

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
path_comparison_t<model_type, maker_type>::path_comparison_t(
  model_type const & model, maker_type const & make_subject, path_limits_t limits
) :
    model_{&model},
    make_subject_{&make_subject},
    limits_{limits}
  {
  }

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
auto path_comparison_t<model_type, maker_type>::run() -> result_t
  {
  std::vector<state_t> initial_states;
  std::ranges::copy(model_->initial_states(), std::back_inserter(initial_states));
  if(initial_states.empty())
    return simple_enum::make_unexpected_ec(exploration_error_e::no_initial_states);

  bool go_on{
    std::ranges::all_of(initial_states, [this](state_t const & state) -> bool { return compare_initial(state); })
  };
  for(std::size_t length{1}; go_on and length <= limits_.max_length; ++length)
    {
    std::size_t const compared_before{compared_};
    go_on = std::ranges::all_of(
      initial_states, [this, length](state_t const & state) -> bool { return compare_length(state, length); }
    );
    // Without a path of this length there is no longer one.
    if(compared_ == compared_before)
      break;
    }
  return take_report();
  }

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
auto path_comparison_t<model_type, maker_type>::compare_initial(state_t const & initial_state) -> bool
  {
  difference_ = first_difference(*model_, *make_subject_, initial_state, {});
  return not difference_.has_value();
  }

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
auto path_comparison_t<model_type, maker_type>::compare_length(state_t const & initial_state, std::size_t length)
  -> bool
  {
  path_t path;
  // The events still to be taken after every step of `path`, so there is always one list more than steps.
  std::vector<std::vector<event_t>> pending;
  pending.push_back(reversed_events(initial_state));
  while(not pending.empty())
    {
    if(pending.back().empty())
      {
      pending.pop_back();
      if(not path.empty())
        path.pop_back();
      continue;
      }
    event_t const event{std::move(pending.back().back())};
    pending.back().pop_back();
    auto result{model_->step(path.empty() ? initial_state : path.back().state, event)};
    path.push_back({.state = std::move(result.state), .event = event, .outcome = std::move(result.outcome)});
    if(path.size() < length)
      {
      pending.push_back(reversed_events(path.back().state));
      continue;
      }
    if(not compare_path(initial_state, path))
      return false;
    path.pop_back();
    }
  return true;
  }

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
auto path_comparison_t<model_type, maker_type>::compare_path(state_t const & initial_state, path_t const & path) -> bool
  {
  if(compared_ == limits_.max_paths)
    {
    limit_ = reached_limit_t{.value = limits_.max_paths, .limit = limit_e::max_paths};
    return false;
    }
  difference_ = first_difference(*model_, *make_subject_, initial_state, path);
  if(difference_.has_value())
    return false;
  ++compared_;
  longest_ = path.size();
  return true;
  }

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
auto path_comparison_t<model_type, maker_type>::reversed_events(state_t const & state) const -> std::vector<event_t>
  {
  std::vector<event_t> events;
  std::ranges::copy(events_of(*model_, state), std::back_inserter(events));
  std::ranges::reverse(events);
  return events;
  }

template<concepts::observed_model model_type, concepts::subject_maker_for<model_type> maker_type>
auto path_comparison_t<model_type, maker_type>::take_report() -> comparison_report_t<model_type>
  {
  comparison_e const without_difference{limit_.has_value() ? comparison_e::match_bounded : comparison_e::match};
  comparison_e const verdict{difference_.has_value() ? comparison_e::difference : without_difference};
  return {
    .difference = std::move(difference_),
    .limit = limit_,
    .compared = compared_,
    .longest = longest_,
    .unit = unit_e::paths,
    .verdict = verdict
  };
  }
  }  // namespace state_explorer::detail
