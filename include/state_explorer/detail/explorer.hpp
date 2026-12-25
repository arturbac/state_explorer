#pragma once

#include <state_explorer/errors.h>
#include <state_explorer/reflect.hpp>
#include <state_explorer/report.h>
#include <simple_enum/ranges_views.hpp>
#include <boost/unordered/unordered_node_map.hpp>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <deque>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace state_explorer::detail
  {
/// The events possible in a state, in a fixed order. The result refers to the model and to the state.
template<concepts::model model_type>
[[nodiscard]]
auto events_of(
  model_type const & model [[clang::lifetimebound]], typename model_type::state_t const & state [[clang::lifetimebound]]
) -> concepts::range_of<typename model_type::event_t> auto
  {
  if constexpr(concepts::has_events<model_type>)
    return model.events(state);
  else
    return simple_enum::enum_enumerations<typename model_type::event_t>()
           | std::views::filter(
             [&model, &state](model_type::event_t event) -> bool { return model.possible(state, event); }
           );
  }

/// Counts the use of a rule that applies and tells whether the rule is broken.
template<typename... argument_types, concepts::rule_for<argument_types...> rule_type>
[[nodiscard]]
auto is_broken(rule_type const & rule, rule_use_t & use, argument_types const &... arguments) -> bool
  {
  if(rule.applies != nullptr and not rule.applies(arguments...))
    return false;
  ++use.uses;
  return not rule.holds(arguments...);
  }

/// One breadth-first exploration of a model. Every state is kept whole: with a hash alone a collision would hide a
/// state. The order depends only on the model, never on the hash.
/// Exceptions of the model and std::bad_alloc go to `explore`.
template<concepts::model model_type>
class explorer_t
  {
public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;
  using outcome_t = model_type::outcome_t;
  using result_t = expected_ec<report_t<model_type>>;

private:
  struct node_t;
  using entry_t = std::pair<state_t const, node_t>;

  struct node_t
    {
    entry_t const * parent;
    std::size_t depth;
    std::optional<event_t> event;
    };

  struct hash_t
    {
    [[nodiscard]]
    auto operator()(state_t const & state) const -> std::size_t
      { return hash_of(state); }
    };

  model_type const * model_;
  limits_t limits_;
  // The address of an entry is stable in a node map; `parent` and `pending_` rely on it.
  boost::unordered_node_map<state_t, node_t, hash_t> visited_;
  std::deque<entry_t const *> pending_;
  std::vector<event_kind_t<event_t>> kinds_not_seen_;
  std::vector<rule_use_t> state_rule_uses_;
  std::vector<rule_use_t> step_rule_uses_;
  std::optional<trace_t<model_type>> trace_;
  std::string broken_rule_;
  std::optional<reached_limit_t> limit_;
  std::size_t transitions_{};
  std::size_t depth_{};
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
  auto expand(entry_t const & entry) -> bool;
  [[nodiscard]]
  auto take_step(entry_t const & entry, event_t const & event) -> bool;
  [[nodiscard]]
  auto discover(state_t const & state, entry_t const * parent, std::optional<event_t> const & event) -> bool;

  void stop(verdict_e verdict, std::string_view broken_rule, trace_t<model_type> && trace);
  [[nodiscard]]
  auto trace_to(entry_t const & entry, std::optional<event_t> const & last_event) const -> trace_t<model_type>;
  [[nodiscard]]
  auto take_report() -> report_t<model_type>;
  };

template<concepts::model model_type>
explorer_t<model_type>::explorer_t(model_type const & model, limits_t limits) : model_{&model}, limits_{limits}
  {
  std::ranges::copy(simple_enum::enum_enumerations<event_kind_t<event_t>>(), std::back_inserter(kinds_not_seen_));
  for(auto const & rule: model.state_rules)
    state_rule_uses_.emplace_back(std::string{rule.name}, 0U, rule_scope_e::state);
  if constexpr(not std::same_as<std::remove_cvref_t<decltype(model.step_rules)>, no_step_rules_t>)
    for(auto const & rule: model.step_rules)
      step_rule_uses_.emplace_back(std::string{rule.name}, 0U, rule_scope_e::step);
  }

template<concepts::model model_type>
auto explorer_t<model_type>::run() -> result_t
  {
  bool go_on{true};
  for(state_t const & state: model_->initial_states())
    {
    go_on = discover(state, nullptr, std::nullopt);
    if(not go_on)
      break;
    }
  if(visited_.empty())
    return simple_enum::make_unexpected_ec(exploration_error_e::no_initial_states);

  while(go_on and not pending_.empty())
    {
    entry_t const & entry{*pending_.front()};
    pending_.pop_front();
    go_on = expand(entry);
    }
  return take_report();
  }

template<concepts::model model_type>
auto explorer_t<model_type>::expand(entry_t const & entry) -> bool
  {
  bool has_event{};
  for(event_t const & event: events_of(*model_, entry.first))
    {
    has_event = true;
    if(not take_step(entry, event))
      return false;
    }
  if(has_event or model_->is_final(entry.first))
    return true;
  stop(verdict_e::deadlock, {}, trace_to(entry, std::nullopt));
  return false;
  }

template<concepts::model model_type>
auto explorer_t<model_type>::take_step(entry_t const & entry, event_t const & event) -> bool
  {
  ++transitions_;
  std::erase(kinds_not_seen_, kind_of(event));
  auto const result{model_->step(entry.first, event)};
  // Every transition is checked, also one to a known state.
  if constexpr(not std::same_as<std::remove_cvref_t<decltype(model_->step_rules)>, no_step_rules_t>)
    for(auto && [rule, use]: std::views::zip(model_->step_rules, step_rule_uses_))
      if(is_broken(rule, use, entry.first, event, result.outcome, result.state))
        {
        stop(verdict_e::violation, use.name, trace_to(entry, event));
        return false;
        }
  return discover(result.state, &entry, event);
  }

template<concepts::model model_type>
auto explorer_t<model_type>::discover(
  state_t const & state, entry_t const * parent, std::optional<event_t> const & event
) -> bool
  {
  std::size_t const depth{parent == nullptr ? 0U : parent->second.depth + 1U};
  if(depth > limits_.max_depth)
    {
    if(not visited_.contains(state))
      limit_ = reached_limit_t{.value = limits_.max_depth, .limit = limit_e::max_depth};
    return true;
    }

  auto const [position, added]{visited_.try_emplace(state, node_t{.parent = parent, .depth = depth, .event = event})};
  if(not added)
    return true;
  if(visited_.size() > limits_.max_states)
    {
    visited_.erase(position);
    limit_ = reached_limit_t{.value = limits_.max_states, .limit = limit_e::max_states};
    return false;
    }

  entry_t const & entry{*position};
  depth_ = std::max(depth_, depth);
  for(auto && [rule, use]: std::views::zip(model_->state_rules, state_rule_uses_))
    if(is_broken(rule, use, state))
      {
      stop(verdict_e::violation, use.name, trace_to(entry, std::nullopt));
      return false;
      }
  pending_.push_back(&entry);
  return true;
  }

template<concepts::model model_type>
void explorer_t<model_type>::stop(verdict_e verdict, std::string_view broken_rule, trace_t<model_type> && trace)
  {
  verdict_ = verdict;
  broken_rule_ = broken_rule;
  trace_ = std::move(trace);
  }

template<concepts::model model_type>
auto explorer_t<model_type>::trace_to(entry_t const & entry, std::optional<event_t> const & last_event) const
  -> trace_t<model_type>
  {
  std::vector<event_t> events;
  events.reserve(entry.second.depth + 1U);
  if(last_event.has_value())
    events.emplace_back(*last_event);
  entry_t const * first{&entry};
  // Only an initial state has no event, and only it has no parent.
  for(; first->second.event.has_value(); first = first->second.parent)
    events.emplace_back(*first->second.event);

  // The outcomes are not stored; the steps are deterministic, so they are taken again.
  trace_t<model_type> trace{.steps = {}, .initial_state = first->first};
  trace.steps.reserve(events.size());
  state_t state{first->first};
  for(event_t const & event: events | std::views::reverse)
    {
    auto result{model_->step(state, event)};
    state = result.state;
    trace.steps.push_back({.state = std::move(result.state), .event = event, .outcome = std::move(result.outcome)});
    }
  return trace;
  }

template<concepts::model model_type>
auto explorer_t<model_type>::take_report() -> report_t<model_type>
  {
  bool const bounded{verdict_ == verdict_e::complete and limit_.has_value()};
  std::ranges::move(step_rule_uses_, std::back_inserter(state_rule_uses_));
  return {
    .trace = std::move(trace_),
    .broken_rule = std::move(broken_rule_),
    .kinds_not_seen = std::move(kinds_not_seen_),
    .rule_uses = std::move(state_rule_uses_),
    .limit = bounded ? limit_ : std::nullopt,
    .states = visited_.size(),
    .transitions = transitions_,
    .depth = depth_,
    .verdict = bounded ? verdict_e::bounded : verdict_
  };
  }
  }  // namespace state_explorer::detail
