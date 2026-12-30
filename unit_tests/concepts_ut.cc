#include <state_explorer/concepts.h>
#include <simple_enum/std_format.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <unordered_set>
#include <utility>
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

// Without adl_enum_bounds on purpose: such an enum has no complete list of kinds.
enum struct unbounded_e : uint8_t
  {
  first
  };

enum struct bool_e : bool
  {
  no,
  yes
  };
// The last value has no successor in the underlying type.
enum struct full_e : uint8_t
  {
  first = 254,
  last = 255
  };
enum struct with_gap_e : uint8_t
  {
  first = 1,
  last = 3
  };

// The first bound is not a value of the enum.
enum struct without_first_e : uint8_t
  {
  first = 2,
  last = 3
  };

consteval auto adl_enum_bounds(without_first_e)
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): the wrong bound is what the test is about
  { return simple_enum::adl_info{static_cast<without_first_e>(1), without_first_e::last}; }

consteval auto adl_enum_bounds(bool_e) { return simple_enum::adl_info{bool_e::no, bool_e::yes}; }

consteval auto adl_enum_bounds(full_e) { return simple_enum::adl_info{full_e::first, full_e::last}; }

consteval auto adl_enum_bounds(with_gap_e) { return simple_enum::adl_info{with_gap_e::first, with_gap_e::last}; }

struct state_t
  {
  int value;

  auto operator==(state_t const &) const -> bool = default;
  };

struct state_without_equality_t
  {
  int value;
  };

// Not an aggregate, so its members cannot be read, and without an own hash.
class state_without_hash_t
  {
  int value_{};

public:
  explicit state_without_hash_t(int value);

  auto operator==(state_without_hash_t const &) const -> bool = default;
  };

struct event_with_parameter_t
  {
  int parameter;
  event_e kind_value;

  [[nodiscard]]
  auto kind() const -> event_e;
  };

template<typename kind_type>
struct event_with_kind_of_t
  {
  int parameter;

  [[nodiscard]]
  auto kind() const -> kind_type;
  };

// Everything a model needs except the possible events and the step rules.
template<std::copyable state_type, std::copyable event_type>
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

template<std::copyable state_type>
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

struct with_view_of_events_t : common_t<state_t, event_with_parameter_t>
  {
  static auto events(state_t const &) -> std::span<event_with_parameter_t const>;

  static constexpr no_step_rules_t step_rules{};
  };

/// A view that owns its elements. Its move can throw, because the move of the list can.
struct throwing_view_t : std::ranges::view_base
  {
  throwing_view_t(throwing_view_t const &) = delete;
  throwing_view_t(throwing_view_t &&) noexcept(false);
  auto operator=(throwing_view_t const &) -> throwing_view_t & = delete;
  auto operator=(throwing_view_t &&) noexcept(false) -> throwing_view_t &;
  ~throwing_view_t() = default;

  [[nodiscard]]
  auto begin() const -> event_with_parameter_t const *;
  [[nodiscard]]
  auto end() const -> event_with_parameter_t const *;
  };

struct with_throwing_view_t : common_t<state_t, event_with_parameter_t>
  {
  static auto events(state_t const &) -> throwing_view_t;

  static constexpr no_step_rules_t step_rules{};
  };

struct with_both_t : with_possible_t<state_t>
  {
  static auto events(state_t const &) -> std::vector<event_e>;
  };

// `possible` cannot narrow the events with a parameter.
struct with_unused_possible_t : with_events_t
  {
  static auto possible(state_t const &, event_with_parameter_t const &) -> bool;
  };

struct with_changing_events_t : with_possible_t<state_t>
  {
  auto events(state_t const &) -> std::vector<event_e>;
  };

struct with_swapped_possible_t : with_events_t
  {
  static auto possible(event_with_parameter_t const &, state_t const &) -> bool;
  };

struct with_possible_of_kind_t : with_events_t
  {
  static auto possible(state_t const &, event_e) -> bool;
  };

struct with_events_without_state_t : with_possible_t<state_t>
  {
  static auto events() -> std::vector<event_e>;
  };

class with_private_events_t : public with_possible_t<state_t>
  {
  static auto events(state_t const &) -> std::vector<event_e>;
  };

struct final_with_possible_t final : with_possible_t<state_t>
  {
  };

struct final_with_both_t final : with_both_t
  {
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

struct observed_t : with_possible_t<state_t>
  {
  using observation_t = int;

  static auto observe(state_t const &) -> int;
  };

struct with_wrong_observation_t : with_possible_t<state_t>
  {
  using observation_t = int;

  static auto observe(state_t const &) -> long;
  };

struct count_t
  {
  std::size_t uses;
  };

struct count_of_int_t
  {
  int uses;
  };

struct subject_t
  {
  auto apply(event_e) -> event_e;
  [[nodiscard]]
  auto observe() const -> int;
  };

struct subject_without_observation_t
  {
  auto apply(event_e) -> event_e;
  };

using maker_t = auto (*)(state_t const &) -> subject_t;
using reference_maker_t = auto (*)(state_t const &) -> subject_t &;
using maker_from_int_t = auto (*)(int) -> subject_t;

struct own_hash_t
  {
  int value;

  friend auto hash_value(own_hash_t const &) -> std::size_t;
  };

static_assert(concepts::structure<state_t>);
static_assert(not concepts::structure<int>);
static_assert(not concepts::structure<std::array<int, 1>>);
static_assert(not concepts::structure<state_without_hash_t>);

static_assert(concepts::scalar_range<std::array<int, 1>>);
static_assert(not concepts::scalar_range<std::array<state_t, 1>>);
static_assert(not concepts::scalar_range<int>);

static_assert(concepts::unordered_range<std::unordered_set<int>>);
static_assert(not concepts::unordered_range<std::vector<int>>);
static_assert(not concepts::unordered_range<int>);

static_assert(concepts::own_hash<own_hash_t>);
static_assert(not concepts::own_hash<state_t>);

static_assert(concepts::optional_value<std::optional<state_t>>);
static_assert(not concepts::optional_value<state_t>);
static_assert(not concepts::optional_value<std::array<int, 1>>);

static_assert(concepts::boost_hash<int>);
static_assert(concepts::boost_hash<std::optional<int>>);
static_assert(not concepts::boost_hash<state_t>);

static_assert(concepts::pair_value<std::pair<int const, state_t>>);
static_assert(not concepts::pair_value<std::array<int, 2>>);
static_assert(not concepts::pair_value<int>);

static_assert(concepts::hashable<state_t>);
static_assert(concepts::hashable<own_hash_t>);
static_assert(concepts::hashable<std::array<state_t, 1>>);
static_assert(concepts::hashable<event_e>);
static_assert(not concepts::hashable<state_without_hash_t>);

static_assert(concepts::reportable<state_t>);
static_assert(concepts::reportable<event_e>);
static_assert(concepts::reportable<std::array<state_t, 1>>);
static_assert(concepts::reportable<std::pair<int const, state_t>>);
static_assert(concepts::reportable<int>);
static_assert(not concepts::reportable<state_without_hash_t>);

static_assert(concepts::printable<int>);
static_assert(not concepts::printable<state_t>);

static_assert(concepts::outcome<event_e>);
static_assert(not concepts::outcome<state_without_equality_t>);

static_assert(concepts::enum_without_gaps<event_e>);
static_assert(not concepts::enum_without_gaps<unbounded_e>);
static_assert(not concepts::enum_without_gaps<bool_e>);
static_assert(not concepts::enum_without_gaps<full_e>);
static_assert(not concepts::enum_without_gaps<with_gap_e>);
static_assert(not concepts::enum_without_gaps<without_first_e>);

static_assert(concepts::event_with_kind<event_with_parameter_t>);
static_assert(concepts::event_with_kind<event_with_kind_of_t<event_e>>);
static_assert(not concepts::event_with_kind<event_with_kind_of_t<with_gap_e>>);
static_assert(not concepts::event_with_kind<event_with_kind_of_t<bool_e>>);
static_assert(not concepts::event_with_kind<state_t>);

static_assert(concepts::range_of<std::array<int, 1>, int>);
static_assert(not concepts::range_of<std::array<int, 1>, long>);
static_assert(not concepts::range_of<int, int>);

static_assert(concepts::has_possible<with_possible_t<state_t>>);
static_assert(not concepts::has_possible<with_events_t>);
static_assert(concepts::has_events<with_events_t>);
static_assert(not concepts::has_events<with_possible_t<state_t>>);

static_assert(concepts::has_view_of_events<with_view_of_events_t>);
static_assert(not concepts::has_view_of_events<with_events_t>);
static_assert(std::ranges::view<throwing_view_t> and concepts::has_events<with_throwing_view_t>);
static_assert(not concepts::has_view_of_events<with_throwing_view_t>);
static_assert(not concepts::has_view_of_events<with_possible_t<state_t>>);

static_assert(concepts::calls_possible<with_unused_possible_t>);
static_assert(not concepts::calls_possible<with_events_t>);
static_assert(concepts::calls_events<with_changing_events_t>);
static_assert(not concepts::calls_events<with_possible_t<state_t>>);

static_assert(concepts::names_possible<with_possible_t<state_t>>);
static_assert(concepts::names_possible<with_swapped_possible_t>);
static_assert(concepts::names_possible<with_possible_of_kind_t>);
static_assert(concepts::names_possible<final_with_possible_t>);
static_assert(not concepts::names_possible<with_events_t>);
static_assert(not concepts::names_possible<int>);
static_assert(concepts::names_events<with_events_t>);
static_assert(concepts::names_events<with_events_without_state_t>);
static_assert(concepts::names_events<with_private_events_t>);
static_assert(not concepts::names_events<with_possible_t<state_t>>);
static_assert(not concepts::names_events<final_with_possible_t>);

static_assert(concepts::one_source_of_events<with_possible_t<state_t>>);
static_assert(concepts::one_source_of_events<with_events_t>);
static_assert(not concepts::one_source_of_events<with_unused_possible_t>);
static_assert(not concepts::one_source_of_events<with_changing_events_t>);

static_assert(concepts::counts_uses<count_t>);
static_assert(not concepts::counts_uses<count_t const>);
static_assert(not concepts::counts_uses<count_of_int_t>);
static_assert(not concepts::counts_uses<std::size_t>);

static_assert(concepts::rule_for<state_rule_t<state_t>, state_t>);
static_assert(not concepts::rule_for<state_rule_t<state_t>, state_t, state_t>);
static_assert(not concepts::rule_for<state_t, state_t>);

static_assert(concepts::step_rules_of<no_step_rules_t, with_events_t>);
static_assert(concepts::step_rules_of<
              std::array<state_explorer::step_rule_t<state_t, event_with_parameter_t, event_e>, 1>,
              with_events_t>);
static_assert(not concepts::step_rules_of<std::array<state_rule_t<state_t>, 1>, with_events_t>);

static_assert(concepts::state<state_t>);
static_assert(not concepts::state<state_without_equality_t>);
static_assert(not concepts::state<state_without_hash_t>);

static_assert(concepts::event<event_e>);
static_assert(concepts::event<event_with_parameter_t>);
static_assert(not concepts::event<unbounded_e>);
static_assert(not concepts::event<bool_e>);
static_assert(not concepts::event<with_gap_e>);
static_assert(not concepts::event<event_with_kind_of_t<with_gap_e>>);
static_assert(not concepts::event<state_t>);

static_assert(concepts::model<with_possible_t<state_t>>);
static_assert(concepts::model<with_events_t>);
static_assert(not concepts::model<with_possible_t<state_without_equality_t>>);
static_assert(not concepts::model<with_possible_t<state_without_hash_t>>);
static_assert(not concepts::model<with_both_t>);
static_assert(not concepts::model<with_unused_possible_t>);
static_assert(not concepts::model<with_changing_events_t>);
static_assert(not concepts::model<with_swapped_possible_t>);
static_assert(not concepts::model<with_possible_of_kind_t>);
static_assert(not concepts::model<with_events_without_state_t>);
static_assert(not concepts::model<with_private_events_t>);
static_assert(concepts::model<final_with_possible_t>);
static_assert(not concepts::model<final_with_both_t>);
static_assert(not concepts::model<with_neither_t>);
static_assert(not concepts::model<without_step_rules_t>);
static_assert(not concepts::model<with_wrong_step_rules_t>);

static_assert(concepts::observation<int>);
static_assert(not concepts::observation<state_without_equality_t>);

static_assert(concepts::observed_model<observed_t>);
static_assert(not concepts::observed_model<with_possible_t<state_t>>);
static_assert(not concepts::observed_model<with_wrong_observation_t>);

static_assert(concepts::subject_of<subject_t, observed_t>);
static_assert(not concepts::subject_of<subject_without_observation_t, observed_t>);

static_assert(concepts::subject_maker_for<maker_t, observed_t>);
static_assert(not concepts::subject_maker_for<reference_maker_t, observed_t>);
static_assert(not concepts::subject_maker_for<maker_from_int_t, observed_t>);
static_assert(not concepts::subject_maker_for<maker_t, with_possible_t<state_t>>);
  }  // namespace concepts_ut

auto main() -> int {}
