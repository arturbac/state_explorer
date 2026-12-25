#pragma once

#include <state_explorer/concepts.h>
#include <concepts>
#include <type_traits>

// What a rule means, in one place for `explore` and for the search by the compiler.
namespace state_explorer::detail
  {
template<concepts::model model_type>
inline constexpr bool has_step_rules{
  not std::same_as<std::remove_cvref_t<decltype(model_type::step_rules)>, no_step_rules_t>
};

/// Counts the use of a rule that applies and tells whether the rule is broken.
template<typename... argument_types, concepts::rule_for<argument_types...> rule_type, concepts::counts_uses count_type>
[[nodiscard]]
constexpr auto is_broken(rule_type const & rule, count_type & count, argument_types const &... arguments) -> bool
  {
  if(rule.applies != nullptr and not rule.applies(arguments...))
    return false;
  ++count.uses;
  return not rule.holds(arguments...);
  }
  }  // namespace state_explorer::detail
