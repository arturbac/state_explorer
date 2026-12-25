#pragma once

#include <concepts>
#include <string_view>

namespace state_explorer
  {
/// The result of one step of a model: the new state and what the caller of the operation gets.
template<std::copyable state_type, std::copyable outcome_type>
struct step_t
  {
  state_type state;
  outcome_type outcome;
  };

/// A rule that holds in every state in which it applies; without `applies` it applies always.
template<std::copyable state_type>
struct state_rule_t
  {
  std::string_view name;
  bool (*applies)(state_type const &){};
  // Without a default value: the compiler warns when a rule leaves it out.
  bool (*holds)(state_type const &);
  };

/// A rule for one step: the state before, the event, the outcome, the state after.
template<std::copyable state_type, std::copyable event_type, std::copyable outcome_type>
struct step_rule_t
  {
  using predicate_t = bool (*)(state_type const &, event_type const &, outcome_type const &, state_type const &);

  std::string_view name;
  predicate_t applies{};
  // Without a default value: the compiler warns when a rule leaves it out.
  predicate_t holds;
  };

/// Says openly that a model has no step rules; a missing member would hide a misspelled name.
struct no_step_rules_t
  {
  };
  }  // namespace state_explorer
