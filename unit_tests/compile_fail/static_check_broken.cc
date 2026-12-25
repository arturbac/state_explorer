#include <state_explorer/static_check.hpp>
#include <array>
#include <cstdint>

// Must not compile: the message of the compiler names the broken rule and the events. CTest looks for them.
namespace two_owners
  {
enum struct event_e : uint8_t
  {
  give_back,
  take
  };
enum struct outcome_e : uint8_t
  {
  done
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::give_back, event_e::take}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::done}; }

struct state_t
  {
  int owners;

  auto operator==(state_t const &) const -> bool = default;
  };

struct model_t
  {
  using state_t = two_owners::state_t;
  using event_t = event_e;
  using outcome_t = outcome_e;

  static constexpr auto initial_states() -> std::array<state_t, 1> { return {state_t{.owners = 0}}; }

  static constexpr auto possible(state_t state, event_e event) -> bool
    { return event == event_e::take ? state.owners < 2 : state.owners > 0; }

  static constexpr auto step(state_t state, event_e event) -> state_explorer::step_t<state_t, outcome_t>
    {
    state.owners += event == event_e::take ? 1 : -1;
    return {.state = state, .outcome = outcome_e::done};
    }

  static constexpr auto is_final(state_t) -> bool { return false; }

  static constexpr std::array state_rules{state_explorer::state_rule_t<state_t>{
    .name = "at most one owner",
    .applies = nullptr,
    .holds = [](state_t const & state) -> bool { return state.owners <= 1; }
  }};
  static constexpr state_explorer::no_step_rules_t step_rules{};
  };
  }  // namespace two_owners

constexpr state_explorer::limits_t limits{.max_states = 100, .max_depth = 20};
static_assert(
  state_explorer::is_checked(two_owners::model_t{}, limits),
  state_explorer::why_not_checked(two_owners::model_t{}, limits)
);
