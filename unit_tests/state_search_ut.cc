#include <state_explorer/compare.hpp>
#include <state_explorer/explore.hpp>
#include <state_explorer/to_text.hpp>
#include <boost/ut.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <ranges>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// Models larger than one block of states and searches with few numbers. The size of a model is known without a run.
namespace state_search_ut
  {
enum struct event_e : uint8_t
  {
  forward,
  back
  };

enum struct outcome_e : uint8_t
  {
  done
  };

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::forward, event_e::back}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::done}; }

struct plain_state_t
  {
  uint32_t id;

  auto operator==(plain_state_t const &) const -> bool = default;

  static auto of(uint32_t id) -> plain_state_t { return {.id = id}; }
  };

/// Every state has its own memory: the text is longer than the buffer inside std::string.
struct state_with_memory_t
  {
  std::string text;
  uint32_t id;

  auto operator==(state_with_memory_t const &) const -> bool = default;

  static auto of(uint32_t id) -> state_with_memory_t
    { return {.text = std::format("a state with its own memory, number {}", id), .id = id}; }
  };

/// Few states fit in one block of 1 MiB.
struct large_state_t
  {
  static constexpr std::size_t filler_size{8192};

  std::array<uint64_t, filler_size> filler;
  uint32_t id;

  auto operator==(large_state_t const &) const -> bool = default;

  static auto of(uint32_t id) -> large_state_t { return {.filler = {}, .id = id}; }
  };

/// Four hashes for all states.
struct colliding_state_t
  {
  uint32_t id;

  auto operator==(colliding_state_t const &) const -> bool = default;

  friend auto hash_value(colliding_state_t const & state) -> std::size_t { return state.id % 4U; }

  static auto of(uint32_t id) -> colliding_state_t { return {.id = id}; }
  };

struct observation_t
  {
  uint32_t id;

  auto operator==(observation_t const &) const -> bool = default;
  };

/// `width` initial states, each the start of a chain of `length` states. `back` leads to the start of the chain. So
/// there are width * length states, the depth is length - 1, and every step of `forward` has one step of `back`: 2 *
/// width * (length - 1) transitions.
template<state_explorer::concepts::state state_type>
struct chains_t
  {
  using state_t = state_type;
  using event_t = event_e;
  using outcome_t = outcome_e;
  using observation_t = state_search_ut::observation_t;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  std::vector<state_explorer::state_rule_t<state_t>> state_rules{};
  uint32_t width{};
  uint32_t length{};
  static constexpr state_explorer::no_step_rules_t step_rules{};

  [[nodiscard]]
  auto initial_states() const -> std::vector<state_t>
    {
    std::vector<state_t> states{};
    states.reserve(width);
    for(uint32_t const id: std::views::iota(uint32_t{}, width))
      states.emplace_back(state_t::of(id));
    return states;
    }

  [[nodiscard]]
  auto possible(state_t const & state, event_e event) const -> bool
    { return event == event_e::forward ? state.id + width < width * length : state.id >= width; }

  [[nodiscard]]
  auto step(state_t const & state, event_e event) const -> step_t
    {
    return {
      .state = state_t::of(event == event_e::forward ? state.id + width : state.id % width), .outcome = outcome_e::done
    };
    }

  /// Without this a chain of one state would be a deadlock.
  static auto is_final(state_t const &) -> bool { return true; }

  static auto observe(state_t const & state) -> observation_t { return {.id = state.id}; }
  };

using plain_chains_t = chains_t<plain_state_t>;
using chains_with_memory_t = chains_t<state_with_memory_t>;
using large_chains_t = chains_t<large_state_t>;
using colliding_chains_t = chains_t<colliding_state_t>;

/// The code that agrees with the model.
template<state_explorer::concepts::observed_model model_type>
struct subject_t
  {
  model_type const * model;
  model_type::state_t state;

  auto apply(event_e event) -> outcome_e
    {
    auto result{model->step(state, event)};
    state = std::move(result.state);
    return result.outcome;
    }

  [[nodiscard]]
  auto observe() const -> observation_t
    { return model_type::observe(state); }
  };
  }  // namespace state_search_ut

using namespace boost::ut;
using namespace state_search_ut;
using state_explorer::detail::elements_in_block;
using state_explorer::detail::states_in_block;
using state_explorer::exploration_error_e;
using state_explorer::explore;
using state_explorer::limit_e;
using state_explorer::limits_t;
using state_explorer::to_text;
using state_explorer::verdict_e;

namespace
  {
constexpr limits_t wide{.max_states = 1'000'000, .max_depth = 1'000'000};
constexpr uint32_t block{states_in_block};
static_assert(elements_in_block<plain_state_t> == states_in_block);
static_assert(elements_in_block<state_with_memory_t> == states_in_block);
// At most 1 MiB in one block, and at least one element.
template<std::size_t bytes>
using element_t = std::array<char, bytes>;
/// The largest element of a block with all places: 4096 elements of 256 bytes are 1 MiB.
constexpr std::size_t full_block_element{256};
static_assert(elements_in_block<element_t<full_block_element>> == states_in_block);
static_assert(elements_in_block<element_t<2U * full_block_element>> == states_in_block / 2U);
static_assert(elements_in_block<element_t<full_block_element + 1U>> < states_in_block);
static_assert(elements_in_block<element_t<full_block_element * states_in_block>> == 1U);
static_assert(elements_in_block<element_t<(full_block_element * states_in_block) + 1U>> == 1U);
/// The number of large states in one block.
constexpr uint32_t large_block{elements_in_block<large_state_t>};
static_assert(large_block * sizeof(large_state_t) <= full_block_element * states_in_block);
static_assert((large_block + 1U) * sizeof(large_state_t) > full_block_element * states_in_block);
/// The number of states in the blocks that the search uses.
template<state_explorer::concepts::model model_type>
constexpr std::size_t used_block{state_explorer::detail::state_search_t<model_type>::states_t::elements_of_block};
static_assert(used_block<large_chains_t> == large_block);
static_assert(used_block<plain_chains_t> == states_in_block);
// An empty value never means that a state was added.
static_assert(state_explorer::detail::visit_e{} == state_explorer::detail::visit_e::beyond_numbers);
/// Enough states for the set of numbers to grow several times.
constexpr uint32_t many_states{600};
/// Ends in the third block.
constexpr uint32_t long_chain{(2U * block) + 5U};

/// All numbers of `uint8_t`.
constexpr uint32_t few_numbers{256};

template<state_explorer::concepts::model model_type>
[[nodiscard]]
auto explore_with_few_numbers(model_type const & model, limits_t limits)
  -> state_explorer::expected_ec<state_explorer::report_t<model_type>>
  { return state_explorer::detail::explorer_t<model_type, uint8_t>{model, limits}.run(); }

template<state_explorer::concepts::observed_model model_type>
[[nodiscard]]
auto compare_with_few_numbers(model_type const & model, limits_t limits)
  -> state_explorer::expected_ec<state_explorer::comparison_report_t<model_type>>
  {
  auto const make_subject{
    [&model](model_type::state_t const & state) -> subject_t<model_type> { return {.model = &model, .state = state}; }
  };
  using maker_t = std::remove_const_t<decltype(make_subject)>;
  return state_explorer::detail::transition_comparison_t<model_type, maker_t, uint8_t>{model, make_subject, limits}
    .run();
  }

template<state_explorer::concepts::model model_type>
void expect_whole_model(uint32_t width, uint32_t length)
  {
  auto const report{explore(model_type{.width = width, .length = length}, wide)};
  expect(fatal(report.has_value())) << "an error instead of a report";
  expect(report->verdict == verdict_e::complete) << to_text(*report);
  expect(report->states == std::size_t{width} * length) << to_text(*report);
  expect(report->transitions == std::size_t{2} * width * (length - 1U)) << to_text(*report);
  expect(report->depth == length - 1U) << to_text(*report);
  }

suite<"state_search"> const state_search_suite{
  [] -> void
  {
    "models around the end of a block"_test = [] -> void
    {
      for(uint32_t const length: {1U, block - 1U, block, block + 1U, long_chain})
        {
        expect_whole_model<plain_chains_t>(1U, length);
        expect_whole_model<chains_with_memory_t>(1U, length);
        }
    };

    "more initial states than one block"_test = [] -> void
    {
      expect_whole_model<plain_chains_t>(block + 3U, 3U);
      expect_whole_model<chains_with_memory_t>(block + 3U, 3U);
    };

    "large states have smaller blocks"_test = [] -> void
    {
      expect_whole_model<large_chains_t>(1U, (2U * large_block) + 1U);
      expect_whole_model<large_chains_t>(large_block + 1U, 2U);
    };

    "many equal hashes while the set of numbers grows"_test = [] -> void
    {
      expect_whole_model<colliding_chains_t>(1U, many_states);
      expect_whole_model<colliding_chains_t>(many_states, 2U);
    };

    "the shortest way goes through all blocks"_test = [] -> void
    {
      chains_with_memory_t const model{
        .state_rules = {
          {.name = "not the last",
           .applies = nullptr,
           .holds = [](state_with_memory_t const & state) -> bool { return state.id != long_chain - 1U; }}
        },
        .width = 1,
        .length = long_chain
      };
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == verdict_e::violation) << "a complete model";
      expect(fatal(report->trace.has_value())) << "no trace";
      expect(report->trace->initial_state == state_with_memory_t::of(0U)) << report->trace->initial_state.id;
      auto const & steps{report->trace->steps};
      expect(fatal(steps.size() == std::size_t{long_chain - 1U})) << "steps" << steps.size();
      for(auto const [id, step]: std::views::zip(std::views::iota(1U), steps))
        expect(step.event == event_e::forward and step.state == state_with_memory_t::of(id)) << "step" << id;
    };

    "the way starts in the right initial state"_test = [] -> void
    {
      static constexpr uint32_t width{block + 3U};
      static constexpr uint32_t start{block + 1U};
      plain_chains_t const model{
        .state_rules = {
          {.name = "not the end of one chain",
           .applies = nullptr,
           .holds = [](plain_state_t const & state) -> bool { return state.id != start + (2U * width); }}
        },
        .width = width,
        .length = 3
      };
      auto const report{explore(model, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(fatal(report->trace.has_value())) << to_text(*report);
      expect(report->trace->initial_state.id == start) << to_text(*report);
      auto const & steps{report->trace->steps};
      expect(fatal(steps.size() == 2_ul)) << to_text(*report);
      expect(steps.front().state.id == start + width) << to_text(*report);
      expect(steps.back().state.id == start + (2U * width)) << to_text(*report);
    };

    "the address of a state is stable while states are added"_test = [] -> void
    {
      chains_with_memory_t const model{.width = 1, .length = long_chain};
      state_explorer::detail::state_search_t<chains_with_memory_t> search{wide};
      using state_explorer::detail::visit_e;
      expect(search.visit_initial(state_with_memory_t::of(0U)) == visit_e::added) << "the initial state was not added";
      auto const first{search.next()};
      expect(fatal(first.has_value())) << "no initial state";
      std::vector<state_with_memory_t const *> addresses{&search.state_of(*first)};
      for(uint32_t const id: std::views::iota(1U, long_chain))
        {
        expect(search.visit(state_with_memory_t::of(id), event_e::forward) == visit_e::added) << "state" << id;
        addresses.emplace_back(&search.state_of(search.last_added()));
        }
      for(auto const [id, address]: std::views::zip(std::views::iota(0U), addresses))
        expect(*address == state_with_memory_t::of(id)) << "state" << id;
      for(uint32_t const id: std::views::iota(1U, long_chain))
        {
        auto const number{search.next()};
        expect(fatal(number.has_value())) << "no state" << id;
        expect(&search.state_of(*number) == addresses.at(id)) << "state" << id << "moved";
        }
      expect(not search.next().has_value()) << "more states than added";
      expect(search.depth() == 1_ul) << "depth" << search.depth();
    };

    "a limit of states around the end of a block"_test = [] -> void
    {
      plain_chains_t const model{.width = 1, .length = block + 1U};
      auto const smaller{explore(model, {.max_states = block, .max_depth = wide.max_depth})};
      auto const equal{explore(model, {.max_states = block + 1U, .max_depth = wide.max_depth})};
      expect(fatal(smaller.has_value() and equal.has_value())) << "an error instead of a report";
      expect(smaller->verdict == verdict_e::bounded and smaller->states == states_in_block) << to_text(*smaller);
      expect(fatal(smaller->limit.has_value())) << "no limit";
      expect(smaller->limit->limit == limit_e::max_states and smaller->limit->value == states_in_block)
        << to_text(*smaller);
      expect(equal->verdict == verdict_e::complete) << to_text(*equal);
    };

    "a limit of depth around the end of a block"_test = [] -> void
    {
      plain_chains_t const model{.width = 1, .length = block + 1U};
      auto const smaller{explore(model, {.max_states = wide.max_states, .max_depth = block - 1U})};
      auto const equal{explore(model, {.max_states = wide.max_states, .max_depth = block})};
      expect(fatal(smaller.has_value() and equal.has_value())) << "an error instead of a report";
      expect(smaller->verdict == verdict_e::bounded and smaller->states == states_in_block) << to_text(*smaller);
      expect(fatal(smaller->limit.has_value())) << "no limit";
      expect(smaller->limit->limit == limit_e::max_depth) << to_text(*smaller);
      expect(equal->verdict == verdict_e::complete) << to_text(*equal);
    };

    "as many states as numbers and one more"_test = [] -> void
    {
      auto const equal{explore_with_few_numbers(plain_chains_t{.width = 1, .length = few_numbers}, wide)};
      expect(fatal(equal.has_value())) << "an error instead of a report";
      expect(equal->verdict == verdict_e::complete and equal->states == few_numbers) << to_text(*equal);

      auto const more{explore_with_few_numbers(plain_chains_t{.width = 1, .length = few_numbers + 1U}, wide)};
      expect(fatal(not more.has_value())) << "a result without all states";
      expect(more.error() == simple_enum::make_error_code(exploration_error_e::too_many_states))
        << more.error().message();

      auto const more_initial{explore_with_few_numbers(plain_chains_t{.width = few_numbers + 1U, .length = 1}, wide)};
      expect(fatal(not more_initial.has_value())) << "a result without all initial states";
      expect(more_initial.error() == simple_enum::make_error_code(exploration_error_e::too_many_states))
        << more_initial.error().message();
    };

    "a limit comes before the end of the numbers"_test = [] -> void
    {
      plain_chains_t const model{.width = 1, .length = few_numbers + 1U};
      auto const by_states{explore_with_few_numbers(model, {.max_states = few_numbers, .max_depth = wide.max_depth})};
      auto const by_depth{
        explore_with_few_numbers(model, {.max_states = wide.max_states, .max_depth = few_numbers - 1U})
      };
      expect(fatal(by_states.has_value() and by_depth.has_value())) << "an error instead of a report";
      expect(by_states->verdict == verdict_e::bounded and by_states->states == few_numbers) << to_text(*by_states);
      expect(by_depth->verdict == verdict_e::bounded and by_depth->states == few_numbers) << to_text(*by_depth);
    };

    "the comparison of transitions has the same numbers"_test = [] -> void
    {
      auto const equal{compare_with_few_numbers(plain_chains_t{.width = 1, .length = few_numbers}, wide)};
      expect(fatal(equal.has_value())) << "an error instead of a report";
      expect(equal->verdict == state_explorer::comparison_e::match) << to_text(*equal);
      expect(equal->compared == std::size_t{2} * (few_numbers - 1U)) << to_text(*equal);

      auto const more{compare_with_few_numbers(plain_chains_t{.width = 1, .length = few_numbers + 1U}, wide)};
      expect(fatal(not more.has_value())) << "a match without all states";
      expect(more.error() == simple_enum::make_error_code(exploration_error_e::too_many_states))
        << more.error().message();

      auto const more_initial{compare_with_few_numbers(plain_chains_t{.width = few_numbers + 1U, .length = 1}, wide)};
      expect(fatal(not more_initial.has_value())) << "a match without all initial states";
      expect(more_initial.error() == simple_enum::make_error_code(exploration_error_e::too_many_states))
        << more_initial.error().message();
    };
  }
};
  }  // namespace

auto main() -> int {}
