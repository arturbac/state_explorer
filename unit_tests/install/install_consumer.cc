#include <state_explorer/explore.hpp>
#include <state_explorer/to_text.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <print>

// A lamp that can be switched on and off: two states, two transitions. The text and the error message need the compiled
// part of the library, not only its headers.
namespace lamp
  {
enum struct event_e : uint8_t
  {
  switch_on,
  switch_off
  };
enum struct outcome_e : uint8_t
  {
  done
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::switch_on, event_e::switch_off}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::done}; }

struct state_t
  {
  bool on;

  auto operator==(state_t const &) const -> bool = default;
  };

struct model_t
  {
  using state_t = lamp::state_t;
  using event_t = event_e;
  using outcome_t = outcome_e;

  static constexpr std::array<state_explorer::state_rule_t<state_t>, 0> state_rules{};
  static constexpr state_explorer::no_step_rules_t step_rules{};

  static auto initial_states() -> std::array<state_t, 1> { return {state_t{.on = false}}; }

  static auto possible(state_t state, event_e event) -> bool { return state.on == (event == event_e::switch_off); }

  static auto step(state_t, event_e event) -> state_explorer::step_t<state_t, outcome_t>
    { return {.state = {.on = event == event_e::switch_on}, .outcome = outcome_e::done}; }

  static auto is_final(state_t) -> bool { return false; }
  };
  }  // namespace lamp

auto main() -> int
  {
  auto const report{state_explorer::explore(lamp::model_t{}, {.max_states = 10, .max_depth = 10})};
  if(not report)
    {
    std::println(stderr, "not explored: {}", report.error().message());
    return EXIT_FAILURE;
    }
  auto const text{state_explorer::to_text(*report)};
  std::print("{}", text);
  return text == "COMPLETE\nstates 2, transitions 2, depth 1\n" ? EXIT_SUCCESS : EXIT_FAILURE;
  }
