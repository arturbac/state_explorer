#include <state_explorer/concepts.h>
#include <simple_enum/std_format.hpp>
#include <array>
#include <cstdint>
#include <vector>

// The checks are static: the program only has to compile.
namespace concepts_ut
  {
using state_explorer::no_step_rules_t;
using state_explorer::state_rule_t;
namespace concepts = state_explorer::concepts;

enum struct event_e : uint8_t
  {
  first,
  second
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::first, event_e::second}; }

enum struct unbounded_e : uint8_t
  {
  first
  };

struct state_t
  {
  int value;

  auto operator==(state_t const &) const -> bool = default;
  };

// clang-format off: it removes the parentheses around a single member
BOOST_DESCRIBE_STRUCT(state_t, (), (value))
// clang-format on

struct state_without_equality_t
  {
  int value;
  };

// clang-format off: it removes the parentheses around a single member
BOOST_DESCRIBE_STRUCT(state_without_equality_t, (), (value))
// clang-format on

struct state_without_hash_t
  {
  int value;

  auto operator==(state_without_hash_t const &) const -> bool = default;
  };

struct event_with_parameter_t
  {
  int parameter;
  event_e kind_value;

  [[nodiscard]]
  auto kind() const -> event_e;
  };

BOOST_DESCRIBE_STRUCT(event_with_parameter_t, (), (parameter, kind_value))

// Everything a model needs except the possible events and the step rules.
template<typename state_type, typename event_type>
struct common_t
  {
  using state_t = state_type;
  using event_t = event_type;
  using outcome_t = event_e;

  static auto initial_states() -> std::array<state_t, 1>;
  static auto step(state_t const &, event_t const &) -> state_explorer::step_t<state_t, outcome_t>;
  static auto is_final(state_t const &) -> bool;

  static constexpr std::array<state_rule_t<state_t>, 0> state_rules{};
  };

template<typename state_type>
struct with_possible_t : common_t<state_type, event_e>
  {
  static auto possible(state_type const &, event_e) -> bool;

  static constexpr no_step_rules_t step_rules{};
  };

struct with_events_t : common_t<state_t, event_with_parameter_t>
  {
  static auto events(state_t const &) -> std::vector<event_with_parameter_t>;

  static constexpr no_step_rules_t step_rules{};
  };

struct with_both_t : with_possible_t<state_t>
  {
  static auto events(state_t const &) -> std::vector<event_e>;
  };

struct with_neither_t : common_t<state_t, event_e>
  {
  static constexpr no_step_rules_t step_rules{};
  };

struct without_step_rules_t : common_t<state_t, event_e>
  {
  static auto possible(state_t const &, event_e) -> bool;
  };

struct with_wrong_step_rules_t : without_step_rules_t
  {
  static constexpr std::array<state_rule_t<state_t>, 0> step_rules{};
  };

static_assert(concepts::state<state_t>);
static_assert(not concepts::state<state_without_equality_t>);
static_assert(not concepts::state<state_without_hash_t>);

static_assert(concepts::event<event_e>);
static_assert(concepts::event<event_with_parameter_t>);
static_assert(not concepts::event<unbounded_e>);
static_assert(not concepts::event<state_t>);

static_assert(concepts::model<with_possible_t<state_t>>);
static_assert(concepts::model<with_events_t>);
static_assert(not concepts::model<with_possible_t<state_without_equality_t>>);
static_assert(not concepts::model<with_possible_t<state_without_hash_t>>);
static_assert(not concepts::model<with_both_t>);
static_assert(not concepts::model<with_neither_t>);
static_assert(not concepts::model<without_step_rules_t>);
static_assert(not concepts::model<with_wrong_step_rules_t>);
  }  // namespace concepts_ut

auto main() -> int {}
