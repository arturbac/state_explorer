#pragma once

#include <state_explorer/detail/events_of.hpp>
#include <state_explorer/detail/rule_check.hpp>
#include <state_explorer/detail/state_search.hpp>
#include <state_explorer/errors.h>
#include <state_explorer/report.h>
#include <simple_enum/ranges_views.hpp>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace state_explorer::detail
  {
/// One breadth-first exploration of a model: checks the rules and the deadlocks of the states that the search finds.
/// Exceptions of the model and std::bad_alloc go to `explore`. `number_type` as in `state_search_t`.
template<concepts::model model_type, std::unsigned_integral number_type = uint32_t>
class explorer_t
  {
public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;
  using outcome_t = model_type::outcome_t;
  using result_t = expected_ec<report_t<model_type>>;

private:
  using search_t = state_search_t<model_type, number_type>;

  model_type const * model_;
  search_t search_;
  std::vector<event_kind_t<event_t>> kinds_not_seen_;
  std::vector<rule_use_t> state_rule_uses_;
  std::vector<rule_use_t> step_rule_uses_;
  std::optional<trace_t<model_type>> trace_;
  std::string broken_rule_;
  std::size_t transitions_{};
  verdict_e verdict_{verdict_e::complete};

public:
  explorer_t(
    model_type const & model [[clang::lifetimebound]]
    ,
    limits_t limits
  );
  explorer_t(explorer_t const &) = delete;
  explorer_t(explorer_t &&) = delete;
  auto operator=(explorer_t const &) -> explorer_t & = delete;
  auto operator=(explorer_t &&) -> explorer_t & = delete;
  ~explorer_t() = default;

  /// Called once.
  [[nodiscard]]
  auto run() -> result_t;

private:
  // The functions below return false when the exploration ends.
  [[nodiscard]]
  auto expand(number_type number) -> bool;
  [[nodiscard]]
  auto take_step(number_type number, event_t const & event) -> bool;
  [[nodiscard]]
  auto check(visit_e visit) -> bool;
  /// The rules for the state that the search added last.
  [[nodiscard]]
  auto check_added() -> bool;

  void stop(verdict_e verdict, std::string_view broken_rule, trace_t<model_type> && trace);
  [[nodiscard]]
  auto take_report() -> report_t<model_type>;
  };

template<concepts::model model_type, std::unsigned_integral number_type>
explorer_t<model_type, number_type>::explorer_t(model_type const & model, limits_t limits) :
    model_{&model},
    search_{limits}
  {
  std::ranges::copy(simple_enum::enum_enumerations<event_kind_t<event_t>>(), std::back_inserter(kinds_not_seen_));
  for(auto const & rule: model.state_rules)
    state_rule_uses_.emplace_back(std::string{rule.name}, 0U, rule_scope_e::state);
  if constexpr(has_step_rules<model_type>)
    for(auto const & rule: model.step_rules)
      step_rule_uses_.emplace_back(std::string{rule.name}, 0U, rule_scope_e::step);
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto explorer_t<model_type, number_type>::run() -> result_t
  {
  bool go_on{true};
  for(state_t const & state: model_->initial_states())
    {
    go_on = check(search_.visit_initial(state));
    if(not go_on)
      break;
    }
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

template<concepts::model model_type, std::unsigned_integral number_type>
auto explorer_t<model_type, number_type>::expand(number_type number) -> bool
  {
  state_t const & state{search_.state_of(number)};
  bool has_event{};
  for(event_t const & event: events_of(*model_, state))
    {
    has_event = true;
    if(not take_step(number, event))
      return false;
    }
  if(has_event or model_->is_final(state))
    return true;
  stop(verdict_e::deadlock, {}, search_.trace_to(*model_, number, std::nullopt));
  return false;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto explorer_t<model_type, number_type>::take_step(number_type number, event_t const & event) -> bool
  {
  state_t const & state{search_.state_of(number)};
  ++transitions_;
  std::erase(kinds_not_seen_, kind_of(event));
  auto const result{model_->step(state, event)};
  // Every transition is checked, also one to a known state.
  if constexpr(has_step_rules<model_type>)
    for(auto && [rule, use]: std::views::zip(model_->step_rules, step_rule_uses_))
      if(is_broken(rule, use, state, event, result.outcome, result.state))
        {
        stop(verdict_e::violation, use.name, search_.trace_to(*model_, number, event));
        return false;
        }
  return check(search_.visit(result.state, event));
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto explorer_t<model_type, number_type>::check(visit_e visit) -> bool
  { return visit == visit_e::added ? check_added() : goes_on(visit); }

template<concepts::model model_type, std::unsigned_integral number_type>
auto explorer_t<model_type, number_type>::check_added() -> bool
  {
  number_type const number{search_.last_added()};
  state_t const & state{search_.state_of(number)};
  for(auto && [rule, use]: std::views::zip(model_->state_rules, state_rule_uses_))
    if(is_broken(rule, use, state))
      {
      stop(verdict_e::violation, use.name, search_.trace_to(*model_, number, std::nullopt));
      return false;
      }
  return true;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
void explorer_t<model_type, number_type>::stop(
  verdict_e verdict, std::string_view broken_rule, trace_t<model_type> && trace
)
  {
  verdict_ = verdict;
  broken_rule_ = broken_rule;
  trace_ = std::move(trace);
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto explorer_t<model_type, number_type>::take_report() -> report_t<model_type>
  {
  bool const bounded{verdict_ == verdict_e::complete and search_.limit().has_value()};
  std::ranges::move(step_rule_uses_, std::back_inserter(state_rule_uses_));
  return {
    .trace = std::move(trace_),
    .broken_rule = std::move(broken_rule_),
    .kinds_not_seen = std::move(kinds_not_seen_),
    .rule_uses = std::move(state_rule_uses_),
    .limit = bounded ? search_.limit() : std::nullopt,
    .states = search_.states(),
    .transitions = transitions_,
    .depth = search_.depth(),
    .verdict = bounded ? verdict_e::bounded : verdict_
  };
  }
  }  // namespace state_explorer::detail
