#include <state_explorer/compare.hpp>
#include <state_explorer/to_text.hpp>
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <new>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

// A small registry of one lease with an owner, a deadline, refusals and effects: the model, the code and its variants,
// each with one defect.
namespace compare_ut
  {
enum struct phase_e : uint8_t
  {
  free,
  held,
  overdue
  };
enum struct event_e : uint8_t
  {
  start,
  time_before_deadline,
  time_after_deadline,
  end_by_owner,
  end_by_stranger
  };
enum struct result_e : uint8_t
  {
  done,
  busy,
  not_held,
  not_owner,
  too_late
  };
enum struct effect_e : uint8_t
  {
  granted,
  released,
  expired
  };

consteval auto adl_enum_bounds(phase_e) { return simple_enum::adl_info{phase_e::free, phase_e::overdue}; }

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::start, event_e::end_by_stranger}; }

consteval auto adl_enum_bounds(result_e) { return simple_enum::adl_info{result_e::done, result_e::too_late}; }

consteval auto adl_enum_bounds(effect_e) { return simple_enum::adl_info{effect_e::granted, effect_e::expired}; }

/// A list of events that can be neither copied nor moved.
class pinned_events_t
  {
  std::vector<event_e> events_;

public:
  explicit pinned_events_t(std::vector<event_e> && events) noexcept : events_{std::move(events)} {}

  pinned_events_t(pinned_events_t const &) = delete;
  pinned_events_t(pinned_events_t &&) = delete;
  auto operator=(pinned_events_t const &) -> pinned_events_t & = delete;
  auto operator=(pinned_events_t &&) -> pinned_events_t & = delete;
  ~pinned_events_t() = default;

  [[nodiscard]]
  auto begin() const noexcept [[clang::lifetimebound]] -> std::vector<event_e>::const_iterator
    { return events_.begin(); }

  [[nodiscard]]
  auto end() const noexcept [[clang::lifetimebound]] -> std::vector<event_e>::const_iterator
    { return events_.end(); }
  };

struct state_t
  {
  phase_e phase;

  auto operator==(state_t const &) const -> bool = default;
  };

struct outcome_t
  {
  std::vector<effect_e> effects;
  result_e result;

  auto operator==(outcome_t const &) const -> bool = default;
  };

struct observation_t
  {
  bool held;

  auto operator==(observation_t const &) const -> bool = default;
  };

/// The longest of the shortest ways to a state has 2 steps. Counted by hand: 3 events in `free`, 5 in `held` and 3 in
/// `overdue`, so there are 3 paths of length 1, 11 of length 2 and 43 of length 3.
struct model_t
  {
  using state_t = compare_ut::state_t;
  using event_t = event_e;
  using outcome_t = compare_ut::outcome_t;
  using observation_t = compare_ut::observation_t;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static constexpr std::array<state_explorer::state_rule_t<state_t>, 0> state_rules{};
  static constexpr state_explorer::no_step_rules_t step_rules{};

  static auto initial_states() -> std::array<state_t, 1> { return {state_t{.phase = phase_e::free}}; }

  static auto possible(state_t state, event_e event) -> bool
    {
    bool const is_time{event == event_e::time_before_deadline or event == event_e::time_after_deadline};
    return not is_time or state.phase == phase_e::held;
    }

  static auto step(state_t state, event_e event) -> step_t
    {
    switch(event)
      {
      case event_e::start:                return start(state);
      case event_e::time_before_deadline: return {.state = state, .outcome = {.effects = {}, .result = result_e::done}};
      case event_e::time_after_deadline:
        return {.state = {.phase = phase_e::overdue}, .outcome = {.effects = {}, .result = result_e::done}};
      case event_e::end_by_owner: return end_by_owner(state);
      case event_e::end_by_stranger:
        return {
          .state = state,
          .outcome = {.effects = {}, .result = state.phase == phase_e::free ? result_e::not_held : result_e::not_owner}
        };
      }
    std::unreachable();
    }

  static auto is_final(state_t) -> bool { return false; }

  static auto observe(state_t state) -> observation_t { return {.held = state.phase != phase_e::free}; }

private:
  static auto start(state_t state) -> step_t
    {
    switch(state.phase)
      {
      case phase_e::free:
        return {
          .state = {.phase = phase_e::held}, .outcome = {.effects = {effect_e::granted}, .result = result_e::done}
        };
      case phase_e::held: return {.state = state, .outcome = {.effects = {}, .result = result_e::busy}};
      case phase_e::overdue:
        return {
          .state = {.phase = phase_e::held},
          .outcome = {.effects = {effect_e::expired, effect_e::granted}, .result = result_e::done}
        };
      }
    std::unreachable();
    }

  static auto end_by_owner(state_t state) -> step_t
    {
    if(state.phase == phase_e::free)
      return {.state = state, .outcome = {.effects = {}, .result = result_e::not_held}};
    return {
      .state = {.phase = phase_e::free},
      .outcome = {
        .effects = {effect_e::released}, .result = state.phase == phase_e::overdue ? result_e::too_late : result_e::done
      }
    };
    }
  };

struct without_initial_states_t : model_t
  {
  static auto initial_states() -> std::array<state_t, 0> { return {}; }
  };

/// A defect at the end of a lease needs one step from the second initial state and two steps from the first one.
struct two_initial_states_t : model_t
  {
  static auto initial_states() -> std::array<state_t, 2>
    { return {state_t{.phase = phase_e::free}, state_t{.phase = phase_e::held}}; }
  };

/// One event and then nothing.
struct ending_t : model_t
  {
  static auto possible(state_t state, event_e event) -> bool
    { return state.phase == phase_e::free and event == event_e::start; }
  };

/// The code: real numbers for the time and the clients, and no phases.
struct lease_t
  {
  int owner;
  int deadline;
  };

struct registry_t
  {
  static constexpr int duration{10};

  std::optional<lease_t> lease;
  int now{};

  auto start(int client) -> outcome_t
    {
    if(lease.has_value() and now <= lease->deadline)
      return {.effects = {}, .result = result_e::busy};
    outcome_t outcome{.effects = {}, .result = result_e::done};
    if(lease.has_value())
      outcome.effects.push_back(effect_e::expired);
    outcome.effects.push_back(effect_e::granted);
    lease = lease_t{.owner = client, .deadline = now + duration};
    return outcome;
    }

  auto end(int client) -> outcome_t
    {
    if(not lease.has_value())
      return {.effects = {}, .result = result_e::not_held};
    if(lease->owner != client)
      return {.effects = {}, .result = result_e::not_owner};
    bool const too_late{now > lease->deadline};
    lease.reset();
    return {.effects = {effect_e::released}, .result = too_late ? result_e::too_late : result_e::done};
    }
  };

/// The variants of the code: how a call reaches the registry.
struct right_code_t
  {
  static auto start(registry_t & registry, int client) -> outcome_t { return registry.start(client); }

  static auto end(registry_t & registry, int client) -> outcome_t { return registry.end(client); }
  };

/// P3: the deadline is not checked at the end of a lease.
struct ignores_deadline_t
  {
  static auto start(registry_t & registry, int client) -> outcome_t { return registry.start(client); }

  static auto end(registry_t & registry, int client) -> outcome_t
    {
    auto outcome{registry.end(client)};
    if(outcome.result == result_e::too_late)
      outcome.result = result_e::done;
    return outcome;
    }
  };

/// P10: a hidden state, the second lease is refused.
struct gives_one_lease_t
  {
  bool used{};

  auto start(registry_t & registry, int client) const -> outcome_t
    {
    if(used)
      return {.effects = {}, .result = result_e::busy};
    return registry.start(client);
    }

  auto end(registry_t & registry, int client) -> outcome_t
    {
    auto outcome{registry.end(client)};
    used = used or not outcome.effects.empty();
    return outcome;
    }
  };

/// P11: the owner is not checked.
struct accepts_stranger_t
  {
  static auto start(registry_t & registry, int client) -> outcome_t { return registry.start(client); }

  static auto end(registry_t & registry, int client) -> outcome_t
    { return registry.end(registry.lease.has_value() ? registry.lease->owner : client); }
  };

/// P12: the effect of the end is lost, the state is right.
struct loses_effect_t
  {
  static auto start(registry_t & registry, int client) -> outcome_t { return registry.start(client); }

  static auto end(registry_t & registry, int client) -> outcome_t
    {
    auto outcome{registry.end(client)};
    outcome.effects.clear();
    return outcome;
    }
  };

/// The outcome of the end is right, but the lease stays.
struct keeps_lease_t
  {
  static auto start(registry_t & registry, int client) -> outcome_t { return registry.start(client); }

  static auto end(registry_t & registry, int client) -> outcome_t
    {
    auto const before{registry.lease};
    auto outcome{registry.end(client)};
    registry.lease = before;
    return outcome;
    }
  };

/// A free lease is reported as the lease of somebody else.
struct refuses_wrongly_t
  {
  static auto start(registry_t & registry, int client) -> outcome_t { return registry.start(client); }

  static auto end(registry_t & registry, int client) -> outcome_t
    {
    auto outcome{registry.end(client)};
    if(outcome.result == result_e::not_held)
      outcome.result = result_e::not_owner;
    return outcome;
    }
  };

struct out_of_memory_t
  {
  [[noreturn]]
  static auto start(registry_t &, int) -> outcome_t
    { throw std::bad_alloc{}; }

  static auto end(registry_t & registry, int client) -> outcome_t { return registry.end(client); }
  };

struct throwing_t
  {
  [[noreturn]]
  static auto start(registry_t &, int) -> outcome_t
    { throw std::runtime_error{"subject"}; }

  static auto end(registry_t & registry, int client) -> outcome_t { return registry.end(client); }
  };

/// The same model, but it lists the events itself.
struct model_with_pinned_events_t
  {
  using state_t = model_t::state_t;
  using event_t = model_t::event_t;
  using outcome_t = model_t::outcome_t;
  using observation_t = model_t::observation_t;
  using step_t = model_t::step_t;

  static constexpr std::array<state_explorer::state_rule_t<state_t>, 0> state_rules{};
  static constexpr state_explorer::no_step_rules_t step_rules{};

  static auto initial_states() -> std::array<state_t, 1> { return model_t::initial_states(); }

  static auto events(state_t state) -> pinned_events_t
    {
    std::vector<event_e> events{};
    std::ranges::copy_if(
      simple_enum::enum_enumerations<event_e>(),
      std::back_inserter(events),
      [state](event_e event) -> bool { return model_t::possible(state, event); }
    );
    return pinned_events_t{std::move(events)};
    }

  static auto step(state_t state, event_e event) -> step_t { return model_t::step(state, event); }

  static auto is_final(state_t state) -> bool { return model_t::is_final(state); }

  static auto observe(state_t state) -> observation_t { return model_t::observe(state); }
  };

namespace concepts
  {
  template<typename type>
  concept code = std::default_initializable<type> and requires(type & code, registry_t & registry, int client) {
    { code.start(registry, client) } -> std::same_as<outcome_t>;
      { code.end(registry, client) } -> std::same_as<outcome_t>;
  };

  static_assert(code<right_code_t>);
  static_assert(code<gives_one_lease_t>);
  static_assert(not code<registry_t>);
  }  // namespace concepts

/// Turns the events of the model into calls with real values.
template<concepts::code code_type>
class subject_t
  {
  static constexpr int owner{1};
  static constexpr int stranger{2};

  registry_t registry_;
  code_type code_{};

public:
  explicit subject_t(registry_t const & registry) : registry_{registry} {}

  auto apply(event_e event) -> outcome_t
    {
    switch(event)
      {
      case event_e::start:                return code_.start(registry_, owner);
      case event_e::time_before_deadline: return move_time(0);
      case event_e::time_after_deadline:  return move_time(1);
      case event_e::end_by_owner:         return code_.end(registry_, owner);
      case event_e::end_by_stranger:      return code_.end(registry_, stranger);
      }
    std::unreachable();
    }

  [[nodiscard]]
  auto observe() const -> observation_t
    { return {.held = registry_.lease.has_value()}; }

private:
  auto move_time(int after_deadline) -> outcome_t
    {
    if(registry_.lease.has_value())
      registry_.now = registry_.lease->deadline + after_deadline;
    return {.effects = {}, .result = result_e::done};
    }
  };
  }  // namespace compare_ut

using namespace boost::ut;
using namespace compare_ut;
using state_explorer::compare_paths;
using state_explorer::compare_transitions;
using state_explorer::comparison_e;
using state_explorer::exploration_error_e;
using state_explorer::limit_e;
using state_explorer::limits_t;
using state_explorer::path_limits_t;
using state_explorer::to_text;

namespace
  {
constexpr limits_t wide{.max_states = 100, .max_depth = 100};
constexpr std::size_t transitions{3 + 5 + 3};
constexpr path_limits_t three_steps{.max_length = 3, .max_paths = 1'000};
constexpr std::size_t paths_to_2{3 + 11};
constexpr std::size_t paths_to_3{paths_to_2 + 43};

using report_t = state_explorer::comparison_report_t<model_t>;
using outcome_values_t = state_explorer::outcome_values_t<model_t>;
using observation_values_t = state_explorer::observation_values_t<model_t>;

template<compare_ut::concepts::code code_type>
constexpr auto make_subject{[](state_t) -> subject_t<code_type> { return subject_t<code_type>{registry_t{}}; }};

constexpr auto make_held{
  [](state_t) -> subject_t<right_code_t>
  { return subject_t<right_code_t>{registry_t{.lease = lease_t{.owner = 1, .deadline = registry_t::duration}}}; }
};

/// The code begins with a lease when the state of the model has one.
constexpr auto make_from_phase{
  [](state_t state) -> subject_t<loses_effect_t>
  {
    if(state.phase == phase_e::free)
      return subject_t<loses_effect_t>{registry_t{}};
    return subject_t<loses_effect_t>{registry_t{.lease = lease_t{.owner = 1, .deadline = registry_t::duration}}};
  }
};

/// One step, and it begins in the second initial state.
[[nodiscard]]
auto comes_from_second_state(state_explorer::comparison_report_t<two_initial_states_t> const & report) -> bool
  {
  return report.difference.has_value() and report.difference->trace.initial_state.phase == phase_e::held
         and report.difference->trace.steps.size() == 1U;
  }

/// Tells whether the difference comes after exactly these events.
[[nodiscard]]
auto differs_after(report_t const & report, std::vector<event_e> const & events) -> bool
  {
  return report.difference.has_value()
         and std::ranges::equal(
           report.difference->trace.steps, events, {}, &state_explorer::trace_t<model_t>::step_t::event
         );
  }

suite<"compare_paths"> const compare_paths_suite{
  [] -> void
  {
    "P3: a defect that needs three steps"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_subject<ignores_deadline_t>, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(fatal(report->verdict == comparison_e::difference and report->difference.has_value())) << to_text(*report);
      expect(differs_after(*report, {event_e::start, event_e::time_after_deadline, event_e::end_by_owner}))
        << to_text(*report);
      auto const * const values{std::get_if<outcome_values_t>(&report->difference->values)};
      expect(fatal(values != nullptr)) << to_text(*report);
      expect(values->model.result == result_e::too_late and values->code.result == result_e::done) << to_text(*report);
    };

    "P4: the right code"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_subject<right_code_t>, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::match and not report->difference.has_value()) << to_text(*report);
      expect(report->compared == paths_to_3 and report->longest == 3_ul) << to_text(*report);
      expect(to_text(*report) == "MATCH\ncompared without a difference: 57 paths, longest sequence 3\n")
        << to_text(*report);
    };

    "P10: a defect only on the second way to a state"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_subject<gives_one_lease_t>, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::difference) << to_text(*report);
      expect(differs_after(*report, {event_e::start, event_e::end_by_owner, event_e::start})) << to_text(*report);
    };

    "P11: the code accepts a call that the model refuses"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_subject<accepts_stranger_t>, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::difference) << to_text(*report);
      expect(differs_after(*report, {event_e::start, event_e::end_by_stranger})) << to_text(*report);
      // The three paths of length 1 and the first four of the five that begin with `start`.
      expect(to_text(*report).starts_with(
        "DIFFERENCE: outcome\n"
        "compared without a difference: 7 paths, longest sequence 2\n"
        "model: effects=[] result=not_owner\n"
        "code: effects=[released] result=done\n"
        "  0"
      )) << to_text(*report);
    };

    "P12: the code gives another effect in the same state"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_subject<loses_effect_t>, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(fatal(report->verdict == comparison_e::difference and report->difference.has_value())) << to_text(*report);
      expect(differs_after(*report, {event_e::start, event_e::end_by_owner})) << to_text(*report);
      auto const * const values{std::get_if<outcome_values_t>(&report->difference->values)};
      expect(fatal(values != nullptr)) << to_text(*report);
      expect(values->model.effects == std::vector{effect_e::released} and values->code.effects.empty())
        << to_text(*report);
    };

    "a different observation after an equal outcome"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_subject<keeps_lease_t>, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(fatal(report->verdict == comparison_e::difference and report->difference.has_value())) << to_text(*report);
      expect(differs_after(*report, {event_e::start, event_e::end_by_owner})) << to_text(*report);
      auto const * const values{std::get_if<observation_values_t>(&report->difference->values)};
      expect(fatal(values != nullptr)) << to_text(*report);
      expect(not values->model.held and values->code.held) << to_text(*report);
      expect(to_text(*report).starts_with("DIFFERENCE: observation\n")) << to_text(*report);
    };

    "the shortest difference comes from the second initial state"_test = [] -> void
    {
      auto const report{compare_paths(two_initial_states_t{}, make_from_phase, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(comes_from_second_state(*report)) << to_text(*report);
    };

    "a different initial observation"_test = [] -> void
    {
      auto const report{compare_paths(model_t{}, make_held, three_steps)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(fatal(report->verdict == comparison_e::difference and report->difference.has_value())) << to_text(*report);
      expect(report->difference->trace.steps.empty() and report->compared == 0_ul) << to_text(*report);
      expect(std::holds_alternative<observation_values_t>(report->difference->values)) << to_text(*report);
    };

    "a limit of paths equal to their number and smaller by one"_test = [] -> void
    {
      auto const equal{
        compare_paths(model_t{}, make_subject<right_code_t>, {.max_length = 2, .max_paths = paths_to_2})
      };
      auto const smaller{
        compare_paths(model_t{}, make_subject<right_code_t>, {.max_length = 2, .max_paths = paths_to_2 - 1})
      };
      expect(fatal(equal.has_value() and smaller.has_value())) << "an error instead of a report";
      expect(equal->verdict == comparison_e::match and equal->compared == paths_to_2) << to_text(*equal);
      expect(smaller->verdict == comparison_e::match_bounded and smaller->compared == paths_to_2 - 1)
        << to_text(*smaller);
      expect(fatal(smaller->limit.has_value())) << "no limit";
      expect(smaller->limit->limit == limit_e::max_paths and smaller->limit->value == paths_to_2 - 1)
        << to_text(*smaller);
      expect(to_text(*smaller).starts_with("MATCH BOUNDED: max_paths 13\n")) << to_text(*smaller);
    };

    "the comparison ends when the model has no longer path"_test = [] -> void
    {
      auto const report{
        compare_paths(ending_t{}, make_subject<right_code_t>, {.max_length = 1'000'000'000, .max_paths = 10})
      };
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::match) << to_text(*report);
      expect(report->compared == 1_ul and report->longest == 1_ul) << to_text(*report);
    };

    "an empty report does not say that the code matches"_test
      = [] -> void { expect(report_t{}.verdict == comparison_e::match_bounded) << to_text(report_t{}); };

    "an execution error is not a report"_test = [] -> void
    {
      auto const code_of{
        [](path_limits_t limits) -> std::error_code
        { return compare_paths(model_t{}, make_subject<right_code_t>, limits).error_or(std::error_code{}); }
      };
      expect(
        code_of({.max_length = 0, .max_paths = 1}) == simple_enum::make_error_code(exploration_error_e::invalid_limits)
      ) << "length 0";
      expect(
        code_of({.max_length = 1, .max_paths = 0}) == simple_enum::make_error_code(exploration_error_e::invalid_limits)
      ) << "paths 0";
      expect(
        compare_paths(without_initial_states_t{}, make_subject<right_code_t>, three_steps).error_or(std::error_code{})
        == simple_enum::make_error_code(exploration_error_e::no_initial_states)
      ) << "no initial states";
    };

    "std::bad_alloc is an error, another exception goes to the caller"_test = [] -> void
    {
      expect(
        compare_paths(model_t{}, make_subject<out_of_memory_t>, three_steps).error_or(std::error_code{})
        == simple_enum::make_error_code(exploration_error_e::out_of_memory)
      ) << "std::bad_alloc";
      expect(
        throws<std::runtime_error>(
          [] -> void { std::ignore = compare_paths(model_t{}, make_subject<throwing_t>, three_steps); }
        )
      ) << "the exception of the subject was lost";
    };
  }
};

static_assert(state_explorer::detail::verdict_of(false, false) == comparison_e::match);
static_assert(state_explorer::detail::verdict_of(false, true) == comparison_e::match_bounded);
static_assert(state_explorer::detail::verdict_of(true, true) == comparison_e::difference);

suite<"compare_transitions"> const compare_transitions_suite{
  [] -> void
  {
    "the shortest difference comes from the second initial state"_test = [] -> void
    {
      auto const report{compare_transitions(two_initial_states_t{}, make_from_phase, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(comes_from_second_state(*report)) << to_text(*report);
    };

    "more initial states than the limit"_test = [] -> void
    {
      auto const report{
        compare_transitions(two_initial_states_t{}, make_from_phase, {.max_states = 1, .max_depth = 0})
      };
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(to_text(*report).starts_with("MATCH BOUNDED: max_states 1\n")) << to_text(*report);
    };

    "P3: a defect that needs three steps"_test = [] -> void
    {
      auto const report{compare_transitions(model_t{}, make_subject<ignores_deadline_t>, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::difference) << to_text(*report);
      expect(differs_after(*report, {event_e::start, event_e::time_after_deadline, event_e::end_by_owner}))
        << to_text(*report);
    };

    "P4: the right code"_test = [] -> void
    {
      auto const report{compare_transitions(model_t{}, make_subject<right_code_t>, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::match and not report->difference.has_value()) << to_text(*report);
      expect(report->compared == transitions and report->longest == 3_ul) << to_text(*report);
      expect(to_text(*report) == "MATCH\ncompared without a difference: 11 transitions, longest sequence 3\n")
        << to_text(*report);
    };

    "a list of events that cannot be moved"_test = [] -> void
    {
      auto const report{compare_transitions(model_with_pinned_events_t{}, make_subject<right_code_t>, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::match and report->compared == transitions) << to_text(*report);
      auto const by_paths{compare_paths(model_with_pinned_events_t{}, make_subject<right_code_t>, three_steps)};
      expect(fatal(by_paths.has_value())) << "an error instead of a report of the paths";
      expect(by_paths->verdict == comparison_e::match and by_paths->compared == paths_to_3) << to_text(*by_paths);
    };

    "P10: a defect only on the second way to a state is not seen"_test = [] -> void
    {
      auto const report{compare_transitions(model_t{}, make_subject<gives_one_lease_t>, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::match and report->compared == transitions) << to_text(*report);
    };

    "P11: the code accepts a call that the model refuses"_test = [] -> void
    {
      auto const report{compare_transitions(model_t{}, make_subject<accepts_stranger_t>, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(differs_after(*report, {event_e::start, event_e::end_by_stranger})) << to_text(*report);
      expect(std::holds_alternative<outcome_values_t>(report->difference->values)) << to_text(*report);
    };

    "P12: the code gives another effect in the same state"_test = [] -> void
    {
      auto const report{compare_transitions(model_t{}, make_subject<loses_effect_t>, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(differs_after(*report, {event_e::start, event_e::end_by_owner})) << to_text(*report);
      expect(std::holds_alternative<outcome_values_t>(report->difference->values)) << to_text(*report);
    };

    "a different initial observation"_test = [] -> void
    {
      auto const report{compare_transitions(model_t{}, make_held, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(differs_after(*report, {}) and report->compared == 0_ul) << to_text(*report);
    };

    "a limit of states equal to the model and smaller by one"_test = [] -> void
    {
      auto const equal{compare_transitions(model_t{}, make_subject<right_code_t>, {.max_states = 3, .max_depth = 100})};
      auto const smaller{
        compare_transitions(model_t{}, make_subject<right_code_t>, {.max_states = 2, .max_depth = 100})
      };
      expect(fatal(equal.has_value() and smaller.has_value())) << "an error instead of a report";
      expect(equal->verdict == comparison_e::match and equal->compared == transitions) << to_text(*equal);
      expect(smaller->verdict == comparison_e::match_bounded) << to_text(*smaller);
      // 3 from `free` and 3 from `held`; the third one leads to the state that is too many.
      expect(smaller->compared == 6_ul and smaller->longest == 2_ul) << to_text(*smaller);
      expect(to_text(*smaller).starts_with("MATCH BOUNDED: max_states 2\n")) << to_text(*smaller);
    };

    "a limit of depth equal to the model and smaller by one"_test = [] -> void
    {
      auto const equal{compare_transitions(model_t{}, make_subject<right_code_t>, {.max_states = 100, .max_depth = 2})};
      auto const smaller{
        compare_transitions(model_t{}, make_subject<right_code_t>, {.max_states = 100, .max_depth = 1})
      };
      expect(fatal(equal.has_value() and smaller.has_value())) << "an error instead of a report";
      expect(equal->verdict == comparison_e::match and equal->compared == transitions) << to_text(*equal);
      expect(smaller->verdict == comparison_e::match_bounded and smaller->compared == 8_ul) << to_text(*smaller);
      expect(to_text(*smaller).starts_with("MATCH BOUNDED: max_depth 1\n")) << to_text(*smaller);
    };

    "a difference after a reached limit has no limit in the report"_test = [] -> void
    {
      // With depth 0 only the events of `free` are taken; the last two are wrong after the first one hit the limit.
      auto const report{
        compare_transitions(model_t{}, make_subject<refuses_wrongly_t>, {.max_states = 100, .max_depth = 0})
      };
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == comparison_e::difference and not report->limit.has_value()) << to_text(*report);
      expect(differs_after(*report, {event_e::end_by_owner})) << to_text(*report);
    };

    "an execution error is not a report"_test = [] -> void
    {
      expect(
        compare_transitions(model_t{}, make_subject<right_code_t>, {.max_states = 0, .max_depth = 1})
          .error_or(std::error_code{})
        == simple_enum::make_error_code(exploration_error_e::invalid_limits)
      ) << "limit of 0 states";
      expect(
        compare_transitions(without_initial_states_t{}, make_subject<right_code_t>, wide).error_or(std::error_code{})
        == simple_enum::make_error_code(exploration_error_e::no_initial_states)
      ) << "no initial states";
    };

    "std::bad_alloc is an error, another exception goes to the caller"_test = [] -> void
    {
      expect(
        compare_transitions(model_t{}, make_subject<out_of_memory_t>, wide).error_or(std::error_code{})
        == simple_enum::make_error_code(exploration_error_e::out_of_memory)
      ) << "std::bad_alloc";
      expect(
        throws<std::runtime_error>(
          [] -> void { std::ignore = compare_transitions(model_t{}, make_subject<throwing_t>, wide); }
        )
      ) << "the exception of the subject was lost";
    };
  }
};
  }  // namespace

auto main() -> int {}
