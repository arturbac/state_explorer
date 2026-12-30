#include "static_check_test.hpp"
#include <state_explorer/explore.hpp>
#include <state_explorer/to_text.hpp>
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <new>
#include <stdexcept>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

// Small graphs whose results are known in advance: the edges are the steps of the model.
namespace explore_ut
  {
enum struct event_e : uint8_t
  {
  a,
  b,
  c
  };
enum struct outcome_e : uint8_t
  {
  done
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::a, event_e::c}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::done}; }

struct node_t
  {
  int id;

  auto operator==(node_t const &) const -> bool = default;
  };

/// Every state has the same hash.
struct colliding_node_t
  {
  int id;

  auto operator==(colliding_node_t const &) const -> bool = default;

  friend auto hash_value(colliding_node_t const &) -> std::size_t { return 0; }
  };

/// The state that the rule `not bad` forbids.
inline constexpr int bad{4};

struct edge_t
  {
  int from;
  int to;
  event_e event;
  };

template<state_explorer::concepts::state state_type>
struct graph_t
  {
  using state_t = state_type;
  using event_t = event_e;
  using outcome_t = outcome_e;
  using step_t = state_explorer::step_t<state_t, outcome_t>;
  using state_rule_t = state_explorer::state_rule_t<state_t>;
  using step_rule_t = state_explorer::step_rule_t<state_t, event_t, outcome_t>;

  std::vector<int> initial;
  std::vector<int> final;
  std::vector<edge_t> edges;
  std::vector<state_rule_t> state_rules{};
  std::vector<step_rule_t> step_rules{};

  [[nodiscard]]
  constexpr auto initial_states() const -> std::vector<state_t>
    {
    std::vector<state_t> states;
    std::ranges::transform(initial, std::back_inserter(states), [](int id) -> state_t { return state_t{.id = id}; });
    return states;
    }

  [[nodiscard]]
  constexpr auto possible(state_t const & state, event_e event) const -> bool
    {
    return std::ranges::any_of(
      edges, [&state, event](edge_t const & edge) -> bool { return edge.from == state.id and edge.event == event; }
    );
    }

  [[nodiscard]]
  constexpr auto step(state_t const & state, event_e event) const -> step_t
    {
    auto const edge{std::ranges::find_if(
      edges, [&state, event](edge_t const & item) -> bool { return item.from == state.id and item.event == event; }
    )};
    return {.state = state_t{.id = edge->to}, .outcome = outcome_e::done};
    }

  [[nodiscard]]
  constexpr auto is_final(state_t const & state) const -> bool
    { return std::ranges::contains(final, state.id); }
  };

using model_t = graph_t<node_t>;

/// A model that lists its events itself; the events have a parameter.
struct counter_event_t
  {
  int amount;

  [[nodiscard]]
  constexpr auto kind() const -> event_e
    { return amount == 1 ? event_e::a : event_e::b; }
  };

struct counter_t
  {
  using state_t = node_t;
  using event_t = counter_event_t;
  using outcome_t = outcome_e;

  static constexpr int last{3};
  static constexpr std::array<state_explorer::state_rule_t<node_t>, 0> state_rules{};
  static constexpr state_explorer::no_step_rules_t step_rules{};

  static constexpr auto initial_states() -> std::array<node_t, 1> { return {node_t{.id = 0}}; }

  static constexpr auto events(node_t const & state) -> std::vector<counter_event_t>
    {
    std::vector<counter_event_t> events;
    for(int const amount: {1, 2})
      if(state.id + amount <= last)
        events.push_back({.amount = amount});
    return events;
    }

  static constexpr auto step(node_t const & state, counter_event_t const & event)
    -> state_explorer::step_t<node_t, outcome_e>
    { return {.state = {.id = state.id + event.amount}, .outcome = outcome_e::done}; }

  static constexpr auto is_final(node_t const & state) -> bool { return state.id == last; }
  };

/// The counter must not reach its last state.
struct limited_counter_t : counter_t
  {
  static constexpr std::array state_rules{state_explorer::state_rule_t<node_t>{
    .name = "below the last", .applies = nullptr, .holds = [](node_t const & state) -> bool { return state.id < last; }
  }};
  };

/// The move of a list can throw, for example the one of std::deque without memory. The search does not move it.
class events_with_throwing_move_t
  {
  std::vector<counter_event_t> events_;

public:
  explicit events_with_throwing_move_t(std::vector<counter_event_t> && events) noexcept : events_{std::move(events)} {}

  events_with_throwing_move_t(events_with_throwing_move_t const &) = delete;

  // The exception is the test.
  // NOLINTBEGIN(*-noexcept-move-constructor,*-noexcept-move-operations,*-exception-escape)
  [[noreturn]]
  events_with_throwing_move_t(events_with_throwing_move_t &&)
    { throw std::bad_alloc{}; }
  // NOLINTEND(*-noexcept-move-constructor,*-noexcept-move-operations,*-exception-escape)

  auto operator=(events_with_throwing_move_t const &) -> events_with_throwing_move_t & = delete;
  auto operator=(events_with_throwing_move_t &&) -> events_with_throwing_move_t & = delete;
  ~events_with_throwing_move_t() = default;

  [[nodiscard]]
  auto begin() const noexcept [[clang::lifetimebound]] -> std::vector<counter_event_t>::const_iterator
    { return events_.begin(); }

  [[nodiscard]]
  auto end() const noexcept [[clang::lifetimebound]] -> std::vector<counter_event_t>::const_iterator
    { return events_.end(); }
  };

struct counter_with_throwing_move_t : counter_t
  {
  static auto events(node_t const & state) -> events_with_throwing_move_t
    { return events_with_throwing_move_t{counter_t::events(state)}; }
  };

struct out_of_memory_t : model_t
  {
  [[noreturn]]
  static auto step(node_t const &, event_e) -> step_t
    { throw std::bad_alloc{}; }
  };

struct throwing_t : model_t
  {
  [[noreturn]]
  static auto step(node_t const &, event_e) -> step_t
    { throw std::runtime_error{"model"}; }
  };
  }  // namespace explore_ut

using namespace boost::ut;
using namespace explore_ut;
using state_explorer::exploration_error_e;
using state_explorer::explore;
using state_explorer::limit_e;
using state_explorer::limits_t;
using state_explorer::to_text;
using state_explorer::verdict_e;

namespace
  {
constexpr limits_t wide{.max_states = 1'000, .max_depth = 100};

template<state_explorer::concepts::state state_type>
[[nodiscard]]
constexpr auto not_bad() -> state_explorer::state_rule_t<state_type>
  {
  return {
    .name = "not bad", .applies = nullptr, .holds = [](state_type const & state) -> bool { return state.id != bad; }
  };
  }

/// 0 -> 1 -> 2 -> 3 -> 0: four states, depth 3. The last step leads back, so it is seen only when the state 3 is
/// expanded.
[[nodiscard]]
constexpr auto ring() -> model_t
  {
  return {
    .initial = {0},
    .final = {},
    .edges = {
      {.from = 0, .to = 1, .event = event_e::a},
      {.from = 1, .to = 2, .event = event_e::a},
      {.from = 2, .to = 3, .event = event_e::a},
      {.from = 3, .to = 0, .event = event_e::b}
    },
  };
  }

/// A long and a short way to the bad state.
template<state_explorer::concepts::state state_type>
[[nodiscard]]
constexpr auto two_ways() -> graph_t<state_type>
  {
  std::vector<edge_t> const edges{
    {.from = 0, .to = 1, .event = event_e::a},
    {.from = 1, .to = 2, .event = event_e::a},
    {.from = 2, .to = bad, .event = event_e::a},
    {.from = 0, .to = 3, .event = event_e::b},
    {.from = 3, .to = bad, .event = event_e::a}
  };
  return {.initial = {0}, .final = {bad}, .edges = edges, .state_rules = {not_bad<state_type>()}};
  }

/// 0 -> 1, the state 1 has no event.
[[nodiscard]]
constexpr auto dead_end() -> model_t
  { return {.initial = {0}, .final = {}, .edges = {{.from = 0, .to = 1, .event = event_e::a}}}; }

[[nodiscard]]
constexpr auto final_end() -> model_t
  {
  auto model{dead_end()};
  model.final = {1};
  return model;
  }

[[nodiscard]]
constexpr auto no_return() -> model_t::step_rule_t
  {
  return {
    .name = "no return",
    .applies = nullptr,
    .holds = [](node_t const &, event_e const & event, outcome_e const &, node_t const &) -> bool
    { return event != event_e::b; }
  };
  }

[[nodiscard]]
constexpr auto idle() -> model_t::state_rule_t
  {
  return {
    .name = "idle",
    .applies = [](node_t const & state) -> bool { return state.id == bad; },
    .holds = [](node_t const &) -> bool { return false; }
  };
  }

[[nodiscard]]
constexpr auto idle_step() -> model_t::step_rule_t
  {
  return {
    .name = "idle step",
    .applies = [](node_t const &, event_e const & event, outcome_e const &, node_t const &) -> bool
    { return event == event_e::c; },
    .holds = [](node_t const &, event_e const &, outcome_e const &, node_t const &) -> bool { return false; }
  };
  }

/// Never broken; it stands before the rule that a test is about.
[[nodiscard]]
constexpr auto kept() -> model_t::state_rule_t
  {
  return {.name = "kept", .applies = nullptr, .holds = [](node_t const & state) -> bool { return state.id >= 0; }};
  }

[[nodiscard]]
constexpr auto kept_step() -> model_t::step_rule_t
  {
  return {
    .name = "kept step",
    .applies = nullptr,
    .holds = [](node_t const & before, event_e const &, outcome_e const &, node_t const &) -> bool
    { return before.id >= 0; }
  };
  }

/// The last step of the ring, which leads to a known state, breaks a step rule.
[[nodiscard]]
constexpr auto ring_without_return() -> model_t
  {
  auto model{ring()};
  model.step_rules = {no_return()};
  return model;
  }

/// With the depth 2 the step 2 -> 3 is beyond the limit, and only then 2 -> 0 breaks the rule.
[[nodiscard]]
constexpr auto broken_after_limit() -> model_t
  {
  auto model{ring_without_return()};
  model.edges.push_back({.from = 2, .to = 0, .event = event_e::b});
  return model;
  }

/// With the depth 2 the step 2 -> 3 breaks the rule and leads to a new state beyond the limit.
[[nodiscard]]
constexpr auto broken_beyond_limit() -> model_t
  {
  return {
    .initial = {0},
    .final = {3},
    .edges
    = {{.from = 0, .to = 1, .event = event_e::a}, {.from = 1, .to = 2, .event = event_e::a}, {.from = 2, .to = 3, .event = event_e::b}},
    .state_rules = {},
    .step_rules = {no_return()}
  };
  }

/// More initial states than the limit `few_states`.
[[nodiscard]]
constexpr auto four_initial() -> model_t
  { return {.initial = {0, 1, 2, 3}, .final = {0, 1, 2, 3}, .edges = {}}; }

[[nodiscard]]
constexpr auto repeated_initial() -> model_t
  { return {.initial = {0, 0}, .final = {0}, .edges = {}, .state_rules = {kept()}}; }

/// With the depth 2 the step 3 -> 4 is beyond the limit, and only then the state `dead` has no event.
[[nodiscard]]
constexpr auto dead_end_after_limit() -> model_t
  {
  constexpr int dead{5};
  return {
    .initial = {0},
    .final = {},
    .edges = {
      {.from = 0, .to = 1, .event = event_e::a},
      {.from = 0, .to = 2, .event = event_e::b},
      {.from = 1, .to = 3, .event = event_e::a},
      {.from = 2, .to = dead, .event = event_e::a},
      {.from = 3, .to = 4, .event = event_e::a}
    }
  };
  }

/// One step breaks a step rule and leads to a state that breaks a state rule.
[[nodiscard]]
constexpr auto both_rules_broken() -> model_t
  {
  return {
    .initial = {0},
    .final = {bad},
    .edges = {{.from = 0, .to = bad, .event = event_e::b}},
    .state_rules = {not_bad<node_t>()},
    .step_rules = {no_return()}
  };
  }

[[nodiscard]]
constexpr auto second_state_rule_broken() -> model_t
  {
  auto model{two_ways<node_t>()};
  model.state_rules = {kept(), not_bad<node_t>()};
  return model;
  }

[[nodiscard]]
constexpr auto second_state_rule_idle() -> model_t
  {
  auto model{ring()};
  model.state_rules = {kept(), idle()};
  return model;
  }

[[nodiscard]]
constexpr auto second_step_rule_broken() -> model_t
  {
  auto model{ring()};
  model.step_rules = {kept_step(), no_return()};
  return model;
  }

[[nodiscard]]
constexpr auto second_step_rule_idle() -> model_t
  {
  auto model{ring()};
  model.step_rules = {kept_step(), idle_step()};
  return model;
  }

[[nodiscard]]
constexpr auto ring_with_idle_state_rule() -> model_t
  {
  auto model{ring()};
  model.state_rules = {idle()};
  return model;
  }

[[nodiscard]]
constexpr auto ring_with_idle_step_rule() -> model_t
  {
  auto model{ring()};
  model.step_rules = {idle_step()};
  return model;
  }

[[nodiscard]]
constexpr auto bad_after_second_initial() -> model_t
  {
  return {
    .initial = {0, 1},
    .final = {0},
    .edges = {{.from = 1, .to = bad, .event = event_e::a}},
    .state_rules = {not_bad<node_t>()}
  };
  }

[[nodiscard]]
constexpr auto bad_initial() -> model_t
  { return {.initial = {bad}, .final = {bad}, .edges = {}, .state_rules = {not_bad<node_t>()}}; }

/// The bad state has no event either.
[[nodiscard]]
constexpr auto bad_dead_end() -> model_t
  {
  return {
    .initial = {0},
    .final = {},
    .edges = {{.from = 0, .to = bad, .event = event_e::a}},
    .state_rules = {not_bad<node_t>()}
  };
  }

[[nodiscard]]
constexpr auto without_initial() -> model_t
  { return {.initial = {}, .final = {}, .edges = {}}; }

[[nodiscard]]
constexpr auto counter() -> counter_t
  { return {}; }

[[nodiscard]]
constexpr auto limited_counter() -> limited_counter_t
  { return {}; }

[[nodiscard]]
constexpr auto state_rule_without_holds() -> model_t
  {
  auto model{ring()};
  model.state_rules = {{.name = "empty", .applies = nullptr, .holds = nullptr}};
  return model;
  }

[[nodiscard]]
constexpr auto step_rule_without_holds() -> model_t
  {
  auto model{ring()};
  model.step_rules = {{.name = "empty step", .applies = nullptr, .holds = nullptr}};
  return model;
  }

using maker_of_a_number_t = auto (*)() -> int;
static_assert(static_check_test::concepts::model_maker<decltype(&ring)>);
static_assert(not static_check_test::concepts::model_maker<maker_of_a_number_t>);
static_assert(not static_check_test::concepts::model_maker<model_t>);

// The texts for a person; the comparison with `explore` is in the last test.
using static_check_test::is_text;
static_assert(is_text<ring, wide>(""));
static_assert(is_text<two_ways<node_t>, wide>("violation: not bad; events: b -> a"));
static_assert(is_text<bad_initial, wide>("violation: not bad; in an initial state"));
static_assert(is_text<dead_end, wide>("deadlock; events: a"));
static_assert(is_text<ring, static_check_test::few_states>("bounded: max_states 3"));
static_assert(is_text<ring, static_check_test::small_depth>("bounded: max_depth 2"));
static_assert(is_text<ring, static_check_test::no_states>("invalid limits: max_states 0"));
static_assert(is_text<ring_with_idle_state_rule, wide>("the rule never applied: idle"));
static_assert(is_text<state_rule_without_holds, wide>("a rule without holds: empty"));
static_assert(is_text<step_rule_without_holds, wide>("a rule without holds: empty step"));
static_assert(is_text<without_initial, wide>("no initial states"));
static_assert(is_text<ring, static_check_test::ring_size>(""));
static_assert(is_text<ring, static_check_test::both_small>("bounded: max_depth 2"));
static_assert(is_text<broken_after_limit, static_check_test::small_depth>("violation: no return; events: a -> a -> b"));
static_assert(
  is_text<broken_beyond_limit, static_check_test::small_depth>("violation: no return; events: a -> a -> b")
);
static_assert(is_text<four_initial, static_check_test::few_states>("bounded: max_states 3"));
static_assert(is_text<dead_end_after_limit, static_check_test::small_depth>("deadlock; events: b -> a"));
static_assert(is_text<limited_counter, wide>("violation: below the last; events: a -> b"));
static_assert(is_text<both_rules_broken, wide>("violation: no return; events: b"));
static_assert(is_text<second_state_rule_broken, wide>("violation: not bad; events: b -> a"));
static_assert(is_text<second_state_rule_idle, wide>("the rule never applied: idle"));
static_assert(is_text<second_step_rule_broken, wide>("violation: no return; events: a -> a -> a -> b"));
static_assert(is_text<second_step_rule_idle, wide>("the rule never applied: idle step"));

suite<"explore"> const explore_suite{
  [] -> void
  {
    "P5: the shorter of two sequences"_test = [] -> void
    {
      auto const report{explore(two_ways<node_t>(), wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::violation) << to_text(*report);
      expect(report->broken_rule == "not bad") << report->broken_rule;
      expect(fatal(report->trace.has_value())) << "no trace";
      auto const & steps{report->trace->steps};
      expect(fatal(steps.size() == 2_ul)) << to_text(*report);
      expect(steps.front().event == event_e::b and steps.back().event == event_e::a) << to_text(*report);
      expect(steps.back().state.id == bad) << to_text(*report);
    };

    "P6: a limit of states equal to the model and smaller by one"_test = [] -> void
    {
      auto const equal{explore(ring(), {.max_states = 4, .max_depth = 100})};
      auto const smaller{explore(ring(), {.max_states = 3, .max_depth = 100})};
      expect(fatal(equal.has_value() and smaller.has_value())) << "an error instead of a report";
      expect(equal->verdict == verdict_e::complete) << to_text(*equal);
      expect(equal->states == 4_ul and equal->transitions == 4_ul and equal->depth == 3_ul) << to_text(*equal);
      expect(smaller->verdict == verdict_e::bounded) << to_text(*smaller);
      expect(smaller->states == 3_ul) << to_text(*smaller);
      expect(fatal(smaller->limit.has_value())) << "no limit";
      expect(smaller->limit->limit == limit_e::max_states and smaller->limit->value == 3_ul) << to_text(*smaller);
      expect(to_text(*equal).starts_with("COMPLETE\n")) << to_text(*equal);
      expect(to_text(*smaller).starts_with("BOUNDED: max_states 3\n")) << to_text(*smaller);
    };

    "P6: a limit of depth equal to the model and smaller by one"_test = [] -> void
    {
      auto const equal{explore(ring(), {.max_states = 1'000, .max_depth = 3})};
      auto const smaller{explore(ring(), {.max_states = 1'000, .max_depth = 2})};
      expect(fatal(equal.has_value() and smaller.has_value())) << "an error instead of a report";
      expect(equal->verdict == verdict_e::complete) << to_text(*equal);
      expect(not equal->limit.has_value()) << to_text(*equal);
      expect(smaller->verdict == verdict_e::bounded) << to_text(*smaller);
      expect(smaller->states == 3_ul and smaller->transitions == 3_ul) << to_text(*smaller);
      expect(fatal(smaller->limit.has_value())) << "no limit";
      expect(smaller->limit->limit == limit_e::max_depth and smaller->limit->value == 2_ul) << to_text(*smaller);
      expect(to_text(*smaller).starts_with("BOUNDED: max_depth 2\n")) << to_text(*smaller);
    };

    "P7: a state without an event, not final and final"_test = [] -> void
    {
      model_t model{.initial = {0}, .final = {}, .edges = {{.from = 0, .to = 1, .event = event_e::a}}};
      auto const deadlock{explore(model, wide)};
      model.final = {1};
      auto const complete{explore(model, wide)};
      expect(fatal(deadlock.has_value() and complete.has_value())) << "an error instead of a report";
      expect(deadlock->verdict == verdict_e::deadlock) << to_text(*deadlock);
      expect(fatal(deadlock->trace.has_value())) << "no trace";
      expect(deadlock->trace->steps.size() == 1_ul) << to_text(*deadlock);
      expect(to_text(*deadlock).starts_with("DEADLOCK\n")) << to_text(*deadlock);
      expect(complete->verdict == verdict_e::complete) << to_text(*complete);
      expect(not complete->trace.has_value()) << to_text(*complete);
    };

    "P8: equal hashes of all states do not change the result"_test = [] -> void
    {
      auto const distinct{explore(two_ways<node_t>(), wide)};
      auto const colliding{explore(two_ways<colliding_node_t>(), wide)};
      expect(fatal(distinct.has_value() and colliding.has_value())) << "an error instead of a report";
      expect(to_text(*distinct) == to_text(*colliding)) << to_text(*distinct) << to_text(*colliding);
    };

    "P9: a kind of event that never occurs"_test = [] -> void
    {
      auto const complete{explore(ring(), wide)};
      auto const bounded{explore(ring(), {.max_states = 1'000, .max_depth = 2})};
      expect(fatal(complete.has_value() and bounded.has_value())) << "an error instead of a report";
      expect(complete->kinds_not_seen == std::vector{event_e::c}) << to_text(*complete);
      expect(to_text(*complete).contains("event kinds not seen: [c]\n")) << to_text(*complete);
      expect(to_text(*bounded).contains("event kinds not seen in the explored part: [b, c]\n")) << to_text(*bounded);
    };

    "P13: a step rule broken only on the way to a known state"_test = [] -> void
    {
      auto model{ring()};
      model.step_rules = {
        {.name = "no return",
         .applies = nullptr,
         .holds = [](node_t const &, event_e const & event, outcome_e const &, node_t const &) -> bool
         { return event != event_e::b; }}
      };
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::violation and report->broken_rule == "no return") << to_text(*report);
      expect(fatal(report->trace.has_value())) << "no trace";
      expect(report->trace->steps.size() == 4_ul) << to_text(*report);
      expect(report->trace->steps.back().state.id == 0_i) << to_text(*report);
      expect(to_text(*report).contains("rule \"no return\": applied in 4 steps\n")) << to_text(*report);
    };

    "P14: a rule that never applies"_test = [] -> void
    {
      auto model{ring()};
      model.state_rules = {
        {.name = "idle",
         .applies = [](node_t const & state) -> bool { return state.id == bad; },
         .holds = [](node_t const &) -> bool { return false; }}
      };
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::complete) << to_text(*report);
      expect(to_text(*report).contains("WARNING: rule \"idle\": applied in 0 states, it checked nothing\n"))
        << to_text(*report);
      auto const bounded{explore(model, {.max_states = 1'000, .max_depth = 2})};
      expect(fatal(bounded.has_value())) << "an error instead of a report";
      expect(to_text(*bounded).contains(
        "WARNING: rule \"idle\": applied in 0 states of the explored part, it checked nothing\n"
      )) << to_text(*bounded);
    };

    "P15: a violation reachable only from the second initial state"_test = [] -> void
    {
      model_t const model{
        .initial = {0, 1},
        .final = {0},
        .edges = {{.from = 1, .to = bad, .event = event_e::a}},
        .state_rules = {not_bad<node_t>()}
      };
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::violation) << to_text(*report);
      expect(fatal(report->trace.has_value())) << "no trace";
      expect(report->trace->initial_state.id == 1_i) << to_text(*report);
    };

    "more initial states than the limit"_test = [] -> void
    {
      auto const report{explore(four_initial(), {.max_states = 3, .max_depth = 100})};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::bounded and report->states == 3_ul) << to_text(*report);
    };

    "the rules see a repeated initial state once"_test = [] -> void
    {
      auto const report{explore(repeated_initial(), wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::complete and report->states == 1_ul) << to_text(*report);
      expect(fatal(report->rule_uses.size() == 1_ul)) << to_text(*report);
      expect(report->rule_uses.front().uses == 1_ul) << to_text(*report);
    };

    "P16: a violation in the initial state"_test = [] -> void
    {
      model_t const model{.initial = {bad}, .final = {bad}, .edges = {}, .state_rules = {not_bad<node_t>()}};
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::violation) << to_text(*report);
      expect(fatal(report->trace.has_value())) << "no trace";
      expect(report->trace->steps.empty()) << to_text(*report);
    };

    "P17: a violation comes before a deadlock in the same state"_test = [] -> void
    {
      model_t const model{
        .initial = {0},
        .final = {},
        .edges = {{.from = 0, .to = bad, .event = event_e::a}},
        .state_rules = {not_bad<node_t>()}
      };
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::violation) << to_text(*report);
    };

    "events with a parameter come from the model"_test = [] -> void
    {
      auto const report{explore(counter_t{}, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::complete) << to_text(*report);
      expect(report->states == 4_ul and report->transitions == 5_ul and report->depth == 2_ul) << to_text(*report);
      expect(report->kinds_not_seen == std::vector{event_e::c}) << to_text(*report);
    };

    "an empty report does not say that the model is checked"_test
      = [] -> void { expect(state_explorer::report_t<model_t>{}.verdict == verdict_e::bounded); };

    "an execution error is not a report"_test = [] -> void
    {
      auto const code_of{
        [](model_t const & model, limits_t limits) -> std::error_code
        { return explore(model, limits).error_or(std::error_code{}); }
      };
      expect(
        code_of(ring(), {.max_states = 0, .max_depth = 1})
        == simple_enum::make_error_code(exploration_error_e::invalid_limits)
      ) << "limit of 0 states";
      expect(
        code_of({.initial = {}, .final = {}, .edges = {}}, wide)
        == simple_enum::make_error_code(exploration_error_e::no_initial_states)
      ) << "no initial states";

      auto without_holds{ring()};
      without_holds.state_rules = {{.name = "empty", .applies = nullptr, .holds = nullptr}};
      expect(code_of(without_holds, wide) == simple_enum::make_error_code(exploration_error_e::invalid_rule))
        << "state rule without holds";
      without_holds.state_rules.clear();
      without_holds.step_rules = {{.name = "empty", .applies = nullptr, .holds = nullptr}};
      expect(code_of(without_holds, wide) == simple_enum::make_error_code(exploration_error_e::invalid_rule))
        << "step rule without holds";
    };

    "std::bad_alloc is an error, another exception goes to the caller"_test = [] -> void
    {
      auto const report{explore(out_of_memory_t{ring()}, wide)};
      expect(fatal(not report.has_value())) << "a result in spite of std::bad_alloc";
      expect(report.error() == simple_enum::make_error_code(exploration_error_e::out_of_memory))
        << report.error().message();
      expect(throws<std::runtime_error>([] -> void { std::ignore = explore(throwing_t{ring()}, wide); }))
        << "the exception of the model was lost";
    };

    "a list of events whose move throws is not moved"_test = [] -> void
    {
      auto const report{explore(counter_with_throwing_move_t{}, wide)};
      expect(fatal(report.has_value())) << report.error_or(std::error_code{}).message();
      expect(report->verdict == verdict_e::complete) << to_text(*report);
      // The states 0 to 3; two events in 0 and 1, one in 2, none in 3.
      expect(report->states == 4_ul and report->transitions == 5_ul) << to_text(*report);
    };

    "the compiler finds the same as explore"_test = [] -> void
    {
      static_check_test::expect_same_for_all<
        ring,
        two_ways<node_t>,
        dead_end,
        final_end,
        ring_without_return,
        ring_with_idle_state_rule,
        ring_with_idle_step_rule,
        bad_after_second_initial,
        bad_initial,
        bad_dead_end,
        without_initial,
        counter,
        limited_counter,
        broken_after_limit,
        broken_beyond_limit,
        four_initial,
        repeated_initial,
        dead_end_after_limit,
        both_rules_broken,
        second_state_rule_broken,
        second_state_rule_idle,
        second_step_rule_broken,
        second_step_rule_idle>();
    };
  }
};
  }  // namespace

auto main() -> int {}
