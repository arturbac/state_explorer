#pragma once

#include <state_explorer/rules.h>
#include <simple_enum/simple_enum.hpp>
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

/// Independent counters that go from 0 to 9 in every order. The size of the model is known without a run: with n
/// counters it has 10^n states, n * 9 * 10^(n-1) transitions and the depth 9 * n.
namespace counters
  {
inline constexpr uint32_t values{10};
inline constexpr uint32_t last_value{values - 1U};

/// Every event adds one to its counter. A model with fewer counters never has the last events.
enum struct event_e : uint8_t
  {
  count_0,
  count_1,
  count_2,
  count_3,
  count_4,
  count_5,
  count_6
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::count_0, event_e::count_6}; }

[[nodiscard]]
constexpr auto index_of(event_e event) noexcept -> std::size_t
  { return std::to_underlying(event); }

/// `history` only makes the state larger. It depends on nothing but the counters, so it adds no states.
template<std::unsigned_integral value_t, std::size_t counter_count, std::size_t history_size>
struct state_t
  {
  std::array<value_t, counter_count> counters;
  std::array<value_t, history_size> history;

  auto operator==(state_t const &) const -> bool = default;
  };

template<std::unsigned_integral value_t, std::size_t counter_count, std::size_t history_size>
struct model_t
  {
  using state_t = counters::state_t<value_t, counter_count, history_size>;
  using event_t = event_e;
  using outcome_t = uint32_t;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static_assert(counter_count >= 1U and counter_count <= index_of(event_e::count_6) + 1U, "every counter has an event");
  static_assert(history_size == 0U or history_size >= counter_count, "every counter has a place");

  static constexpr std::size_t max_active{counter_count};

  /// With fewer places than values a later value takes the place of an earlier one of the same counter, never of
  /// another counter: the order of the events is not visible in the history.
  static constexpr std::size_t places_of_counter{std::min(std::size_t{values}, history_size / counter_count)};

  /// From 1 to `max_active`. The other counters start at the last value.
  std::size_t active;

  static constexpr std::array state_rules{state_explorer::state_rule_t<state_t>{
    .name = "counters in range",
    .holds = [](state_t const & state) -> bool
    { return std::ranges::all_of(state.counters, [](uint32_t value) -> bool { return value <= last_value; }); }
  }};

  static constexpr std::array step_rules{state_explorer::step_rule_t<state_t, event_t, outcome_t>{
    .name = "one more",
    .holds = [](state_t const & before, event_t const & event, outcome_t const & outcome, state_t const & after) -> bool
    { return outcome == before.counters.at(index_of(event)) + 1U and outcome == after.counters.at(index_of(event)); }
  }};

  [[nodiscard]]
  auto initial_states() const -> std::array<state_t, 1>
    {
    state_t state{};
    state.counters.fill(value_t{last_value});
    std::ranges::fill(std::span{state.counters}.first(active), value_t{});
    return {state};
    }

  static auto possible(state_t const & state, event_e event) -> bool
    { return index_of(event) < counter_count and state.counters.at(index_of(event)) < last_value; }

  static auto step(state_t const & state, event_e event) -> step_t
    {
    step_t result{.state = state, .outcome = state.counters.at(index_of(event)) + 1U};
    value_t const value{value_t(result.outcome)};
    result.state.counters.at(index_of(event)) = value;
    if constexpr(history_size != 0U)
      result.state.history.at((index_of(event) * places_of_counter) + (result.outcome % places_of_counter)) = value;
    return result;
    }

  static auto is_final(state_t const & state) -> bool
    {
    return std::ranges::all_of(state.counters, [](uint32_t value) -> bool { return value == last_value; });
    }
  };
  }  // namespace counters
