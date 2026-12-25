#pragma once

#include <state_explorer/explore.hpp>
#include <state_explorer/static_check.hpp>
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <concepts>
#include <format>
#include <string>
#include <string_view>
#include <type_traits>

// The same search by the compiler, at run time and by `explore`. The result of `explore` is the expected one.
namespace static_check_test
  {
namespace concepts
  {
  /// A constexpr function that makes a model.
  template<typename type>
  concept model_maker
    = std::invocable<type const &> and state_explorer::concepts::model<std::invoke_result_t<type const &>>;
  }  // namespace concepts

/// The text of `why_not_checked` computed by the compiler. An array, because a vector cannot leave a constant
/// expression.
template<concepts::model_maker auto make_model, state_explorer::limits_t limits>
[[nodiscard]]
consteval auto text_from_compiler() -> std::array<char, state_explorer::why_not_checked(make_model(), limits).size()>
  {
  std::array<char, state_explorer::why_not_checked(make_model(), limits).size()> text{};
  std::ranges::copy(state_explorer::why_not_checked(make_model(), limits), text.begin());
  return text;
  }

/// True when the compiler gives this text.
template<concepts::model_maker auto make_model, state_explorer::limits_t limits>
[[nodiscard]]
consteval auto is_text(std::string_view expected) -> bool
  { return std::ranges::equal(state_explorer::why_not_checked(make_model(), limits), expected); }

/// The events of a trace of `explore`.
template<state_explorer::concepts::model model_type>
[[nodiscard]]
auto text_of_events(state_explorer::trace_t<model_type> const & trace) -> std::string
  {
  std::string text{trace.steps.empty() ? "; in an initial state" : ""};
  std::string_view separator{"; events: "};
  for(auto const & step: trace.steps)
    {
    text += separator;
    text += simple_enum::enum_name(state_explorer::kind_of(step.event));
    separator = " -> ";
    }
  return text;
  }

/// The text that belongs to the result of `explore`.
template<state_explorer::concepts::model model_type>
[[nodiscard]]
auto text_from_explore(model_type const & model, state_explorer::limits_t limits) -> std::string
  {
  using state_explorer::verdict_e;
  auto const report{state_explorer::explore(model, limits)};
  if(not report)
    return report.error() == simple_enum::make_error_code(state_explorer::exploration_error_e::invalid_limits)
             ? "invalid limits: max_states 0"
           : report.error() == simple_enum::make_error_code(state_explorer::exploration_error_e::no_initial_states)
             ? "no initial states"
             : report.error().message();
  if(report->limit.has_value())
    return std::format("bounded: {} {}", simple_enum::enum_name(report->limit->limit), report->limit->value);
  if(report->verdict == verdict_e::complete)
    {
    auto const unused{std::ranges::find(report->rule_uses, 0U, &state_explorer::rule_use_t::uses)};
    return unused == report->rule_uses.end() ? std::string{} : std::format("the rule never applied: {}", unused->name);
    }
  std::string const events{report->trace.has_value() ? text_of_events<model_type>(*report->trace) : " without a trace"};
  return report->verdict == verdict_e::violation ? std::format("violation: {}{}", report->broken_rule, events)
                                                 : std::format("deadlock{}", events);
  }

template<concepts::model_maker auto make_model, state_explorer::limits_t limits>
void expect_same()
  {
  using boost::ut::expect;
  static constexpr auto from_compiler{text_from_compiler<make_model, limits>()};
  static constexpr bool checked_by_compiler{state_explorer::is_checked(make_model(), limits)};

  auto const model{make_model()};
  std::string const expected{text_from_explore(model, limits)};
  std::string const at_run_time{std::from_range, state_explorer::why_not_checked(model, limits)};
  std::string const by_compiler{std::from_range, from_compiler};
  expect(by_compiler == expected) << "compiler:" << by_compiler << "explore:" << expected;
  expect(at_run_time == expected) << "run time:" << at_run_time << "explore:" << expected;
  expect(checked_by_compiler == expected.empty()) << "is_checked by the compiler, explore:" << expected;
  expect(state_explorer::is_checked(model, limits) == expected.empty()) << "is_checked at run time:" << expected;
  }

inline constexpr state_explorer::limits_t wide{.max_states = 1'000, .max_depth = 100};
inline constexpr state_explorer::limits_t few_states{.max_states = 3, .max_depth = 100};
inline constexpr state_explorer::limits_t small_depth{.max_states = 1'000, .max_depth = 2};
inline constexpr state_explorer::limits_t both_small{.max_states = 3, .max_depth = 2};
/// Four states, depth 3: equal to the ring of explore_ut.cc.
inline constexpr state_explorer::limits_t ring_size{.max_states = 4, .max_depth = 3};
inline constexpr state_explorer::limits_t no_states{.max_states = 0, .max_depth = 100};

/// Every model with every pair of limits.
template<concepts::model_maker auto... make_models>
void expect_same_for_all()
  {
  auto const with_limits{[]<state_explorer::limits_t limits>() -> void { (expect_same<make_models, limits>(), ...); }};
  with_limits.template operator()<wide>();
  with_limits.template operator()<few_states>();
  with_limits.template operator()<small_depth>();
  with_limits.template operator()<both_small>();
  with_limits.template operator()<ring_size>();
  with_limits.template operator()<no_states>();
  }
  }  // namespace static_check_test
