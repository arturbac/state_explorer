#pragma once

#include <state_explorer/rules.h>
#include <simple_enum/simple_enum.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

/// Independent counters that go from 0 to 9 in every order. The size of the model is known without a run: with n
/// counters it has 10^n states, n * 9 * 10^(n-1) transitions and the depth 9 * n.
namespace counters
  {
inline constexpr std::size_t max_counters{6};
inline constexpr uint32_t values{10};
inline constexpr uint32_t last_value{values - 1U};

/// Every event adds one to its counter.
enum struct event_e : uint8_t
  {
  count_0,
  count_1,
  count_2,
  count_3,
  count_4,
  count_5
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::count_0, event_e::count_5}; }

[[nodiscard]]
constexpr auto index_of(event_e event) noexcept -> std::size_t
  { return std::to_underlying(event); }

/// `history` only makes the state larger. It depends on nothing but the counters, so it adds no states.
template<std::size_t history_size>
struct state_t
  {
  std::array<uint32_t, max_counters> counters;
  std::array<uint32_t, history_size> history;

  auto operator==(state_t const &) const -> bool = default;
  };

template<std::size_t history_size>
struct model_t
  {
  using state_t = counters::state_t<history_size>;
  using event_t = event_e;
  using outcome_t = uint32_t;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static_assert(history_size == 0U or history_size >= max_counters * values, "every value of a counter has a place");

  /// From 1 to `max_counters`. The other counters start at the last value.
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
    state.counters.fill(last_value);
    std::ranges::fill(std::span{state.counters}.first(active), 0U);
    return {state};
    }

  static auto possible(state_t const & state, event_e event) -> bool
    { return state.counters.at(index_of(event)) < last_value; }

  static auto step(state_t const & state, event_e event) -> step_t
    {
    step_t result{.state = state, .outcome = state.counters.at(index_of(event)) + 1U};
    result.state.counters.at(index_of(event)) = result.outcome;
    if constexpr(history_size != 0U)
      result.state.history.at((index_of(event) * values) + result.outcome) = result.outcome;
    return result;
    }

  static auto is_final(state_t const & state) -> bool
    {
    return std::ranges::all_of(state.counters, [](uint32_t value) -> bool { return value == last_value; });
    }
  };
  }  // namespace counters
