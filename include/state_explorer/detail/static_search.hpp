#pragma once

#include <state_explorer/detail/events_of.hpp>
#include <state_explorer/report.h>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace state_explorer::detail
  {
/// What the search by the compiler found. Everything except `checked` means that the model is not checked.
enum struct finding_e : uint8_t
  {
  checked,
  violation,
  deadlock,
  max_states_reached,
  max_depth_reached,
  rule_not_used,
  rule_without_holds,
  no_states_allowed,
  no_initial_states
  };

consteval auto adl_enum_bounds(finding_e)
  { return simple_enum::adl_info{finding_e::checked, finding_e::no_initial_states}; }

template<simple_enum::bounded_enum kind_type>
struct static_result_t
  {
  /// The kinds of the events of the shortest sequence to a violation or a deadlock.
  std::vector<kind_type> events;
  /// The rule that is broken, not used or without `holds`.
  std::string_view rule;
  /// An empty result must not say `checked`.
  finding_e finding{finding_e::no_initial_states};
  };

/// How many times a rule applied.
struct rule_count_t
  {
  std::size_t uses;
  };

/// The search of `explorer_t` for a small model, in a form that the compiler can run: the map and the queue of
/// `state_search_t` do not work there. Every new state is compared with all known ones. The order, the limits and the
/// precedence of the findings are those of `explore`. Exceptions of the model and std::bad_alloc go to the caller.
template<concepts::model model_type>
class static_search_t
  {
public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;
  using kind_t = event_kind_t<event_t>;
  using result_t = static_result_t<kind_t>;

private:
  static constexpr bool has_step_rules{
    not std::same_as<std::remove_cvref_t<decltype(std::declval<model_type const &>().step_rules)>, no_step_rules_t>
  };

  struct node_t
    {
    std::size_t parent;
    std::size_t depth;
    state_t state;
    /// The event that leads here; without a meaning for an initial state, which has the depth 0.
    kind_t kind;
    };

  model_type const * model_;
  /// In the order of their discovery, so it is the queue of the search too.
  std::vector<node_t> nodes_;
  std::vector<rule_count_t> state_rule_counts_;
  std::vector<rule_count_t> step_rule_counts_;
  result_t result_{.events = {}, .rule = {}, .finding = finding_e::checked};
  limits_t limits_;

public:
  constexpr static_search_t(model_type const & model [[clang::lifetimebound]], limits_t limits) :
      model_{&model},
      limits_{limits}
    {
    }

  static_search_t(static_search_t const &) = delete;
  static_search_t(static_search_t &&) = delete;
  auto operator=(static_search_t const &) -> static_search_t & = delete;
  auto operator=(static_search_t &&) -> static_search_t & = delete;
  constexpr ~static_search_t() = default;

  /// Called once.
  [[nodiscard]]
  constexpr auto run() -> result_t
    {
    if(can_start() and visit_all())
      find_unused_rule();
    return std::move(result_);
    }

private:
  // The functions below return false when the search ends.
  [[nodiscard]]
  constexpr auto can_start() -> bool
    {
    if(limits_.max_states == 0U)
      return stop(finding_e::no_states_allowed, {});
    if(not prepare_rules(model_->state_rules, state_rule_counts_))
      return false;
    if constexpr(has_step_rules)
      return prepare_rules(model_->step_rules, step_rule_counts_);
    else
      return true;
    }

  [[nodiscard]]
  constexpr auto prepare_rules(std::ranges::input_range auto const & rules, std::vector<rule_count_t> & counts) -> bool
    {
    for(auto const & rule: rules)
      {
      if(rule.holds == nullptr)
        return stop(finding_e::rule_without_holds, rule.name);
      counts.emplace_back(0U);
      }
    return true;
    }

  [[nodiscard]]
  constexpr auto visit_all() -> bool
    {
    for(state_t const & state: model_->initial_states())
      if(not visit({.parent = 0U, .depth = 0U, .state = state, .kind = kind_t{}}))
        return false;
    if(nodes_.empty())
      return stop(finding_e::no_initial_states, {});
    // An index, because `expand` adds nodes and moves them in the memory.
    for(std::size_t current{}; current < nodes_.size(); ++current)
      if(not expand(current))
        return false;
    return result_.finding == finding_e::checked;
    }

  [[nodiscard]]
  constexpr auto expand(std::size_t current) -> bool
    {
    // A copy: the nodes move when a new one is added.
    state_t const state{nodes_.at(current).state};
    bool has_event{};
    for(event_t const & event: events_of(*model_, state))
      {
      has_event = true;
      if(not take_step(current, state, event))
        return false;
      }
    if(has_event or model_->is_final(state))
      return true;
    result_.events = events_to(current);
    return stop(finding_e::deadlock, {});
    }

  [[nodiscard]]
  constexpr auto take_step(std::size_t current, state_t const & state, event_t const & event) -> bool
    {
    auto const next{model_->step(state, event)};
    // Every transition is checked, also one to a known state.
    if constexpr(has_step_rules)
      for(auto && [rule, count]: std::views::zip(model_->step_rules, step_rule_counts_))
        if(is_broken(rule, count, state, event, next.outcome, next.state))
          {
          result_.events = events_to(current);
          result_.events.emplace_back(kind_of(event));
          return stop(finding_e::violation, rule.name);
          }
    return visit(
      {.parent = current, .depth = nodes_.at(current).depth + 1U, .state = next.state, .kind = kind_of(event)}
    );
    }

  [[nodiscard]]
  constexpr auto visit(node_t const & node) -> bool
    {
    if(std::ranges::contains(nodes_, node.state, &node_t::state))
      return true;
    if(node.depth > limits_.max_depth)
      {
      // The search goes on with the states of the allowed depth: a violation there comes before the limit.
      result_.finding = finding_e::max_depth_reached;
      return true;
      }
    if(nodes_.size() == limits_.max_states)
      return stop(finding_e::max_states_reached, {});
    nodes_.emplace_back(node);
    for(auto && [rule, count]: std::views::zip(model_->state_rules, state_rule_counts_))
      if(is_broken(rule, count, node.state))
        {
        result_.events = events_to(nodes_.size() - 1U);
        return stop(finding_e::violation, rule.name);
        }
    return true;
    }

  template<typename... argument_types, concepts::rule_for<argument_types...> rule_type>
  [[nodiscard]]
  static constexpr auto is_broken(rule_type const & rule, rule_count_t & count, argument_types const &... arguments)
    -> bool
    {
    if(rule.applies != nullptr and not rule.applies(arguments...))
      return false;
    ++count.uses;
    return not rule.holds(arguments...);
    }

  constexpr void find_unused_rule()
    {
    if(not are_used(model_->state_rules, state_rule_counts_))
      return;
    if constexpr(has_step_rules)
      std::ignore = are_used(model_->step_rules, step_rule_counts_);
    }

  [[nodiscard]]
  constexpr auto are_used(std::ranges::input_range auto const & rules, std::vector<rule_count_t> const & counts) -> bool
    {
    for(auto && [rule, count]: std::views::zip(rules, counts))
      if(count.uses == 0U)
        return stop(finding_e::rule_not_used, rule.name);
    return true;
    }

  [[nodiscard]]
  constexpr auto events_to(std::size_t index) const -> std::vector<kind_t>
    {
    std::vector<kind_t> events;
    // One more for the event that `take_step` adds.
    events.reserve(nodes_.at(index).depth + 1U);
    for(; nodes_.at(index).depth != 0U; index = nodes_.at(index).parent)
      events.emplace_back(nodes_.at(index).kind);
    std::ranges::reverse(events);
    return events;
    }

  /// Always false, for the caller to return.
  [[nodiscard]]
  constexpr auto stop(finding_e finding, std::string_view rule) -> bool
    {
    result_.finding = finding;
    result_.rule = rule;
    return false;
    }
  };
  }  // namespace state_explorer::detail
