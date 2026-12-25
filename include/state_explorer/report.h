#pragma once

#include <state_explorer/concepts.h>
#include <simple_enum/simple_enum.hpp>
#include <simple_enum/std_format.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace state_explorer
  {
enum struct verdict_e : uint8_t
  {
  complete,
  bounded,
  violation,
  deadlock
  };

consteval auto adl_enum_bounds(verdict_e) { return simple_enum::adl_info{verdict_e::complete, verdict_e::deadlock}; }

enum struct limit_e : uint8_t
  {
  max_states,
  max_depth,
  max_paths
  };

consteval auto adl_enum_bounds(limit_e) { return simple_enum::adl_info{limit_e::max_states, limit_e::max_paths}; }

enum struct rule_scope_e : uint8_t
  {
  state,
  step
  };

consteval auto adl_enum_bounds(rule_scope_e) { return simple_enum::adl_info{rule_scope_e::state, rule_scope_e::step}; }

/// Both limits are always given by the caller. States up to `max_depth` steps from an initial state are expanded.
struct limits_t
  {
  std::size_t max_states;
  std::size_t max_depth;
  };

struct reached_limit_t
  {
  std::size_t value;
  limit_e limit;
  };

/// How many times a rule applied. Zero means that the rule checked nothing.
struct rule_use_t
  {
  std::string name;
  std::size_t uses;
  rule_scope_e scope;
  };

/// The kind of an event: the event itself when it is an enum.
template<simple_enum::bounded_enum type>
[[nodiscard]]
constexpr auto kind_of(type event) noexcept -> type
  { return event; }

template<concepts::event_with_kind type>
[[nodiscard]]
constexpr auto kind_of(type const & event) -> std::remove_cvref_t<decltype(event.kind())>
  { return event.kind(); }

template<concepts::event type>
using event_kind_t = decltype(kind_of(std::declval<type const &>()));

template<concepts::state state_type, concepts::event event_type, concepts::outcome outcome_type>
struct trace_step_t
  {
  state_type state;
  event_type event;
  outcome_type outcome;  // NOLINT(clang-diagnostic-padded): the model gives the types, no order fits all
  };

/// The shortest sequence that leads to a violation, a deadlock or a difference.
template<concepts::model model_type>
struct trace_t
  {
  using step_t
    = trace_step_t<typename model_type::state_t, typename model_type::event_t, typename model_type::outcome_t>;

  std::vector<step_t> steps;
  model_type::state_t initial_state;
  };

/// The result of an exploration. An execution error is never a report, so it cannot be read as "checked".
template<concepts::model model_type>
struct report_t
  {
  /// Present for a violation and a deadlock.
  std::optional<trace_t<model_type>> trace;
  /// The name of the rule for a violation, otherwise empty.
  std::string broken_rule;
  std::vector<event_kind_t<typename model_type::event_t>> kinds_not_seen;
  std::vector<rule_use_t> rule_uses;
  /// Present only for the verdict `bounded`.
  std::optional<reached_limit_t> limit;
  std::size_t states{};
  std::size_t transitions{};
  /// The longest of the shortest ways to a state.
  std::size_t depth{};
  /// An empty report must not say `complete`.
  verdict_e verdict{verdict_e::bounded};
  };
  }  // namespace state_explorer
