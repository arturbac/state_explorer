#pragma once

#include <state_explorer/detail/block_sequence.hpp>
#include <state_explorer/reflect.hpp>
#include <state_explorer/report.h>
#include <boost/unordered/unordered_flat_set.hpp>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace state_explorer::detail
  {
/// What happened to a state that a step leads to. The value 0 is a state that was not kept.
enum struct visit_e : uint8_t
  {
  /// Not kept, because there is no number left for it; the search ends with an error, not with a result.
  beyond_numbers,
  /// Not kept; the search ends.
  beyond_states,
  /// Not kept; the search goes on with the states of the allowed depth.
  beyond_depth,
  known,
  added
  };

consteval auto adl_enum_bounds(visit_e) { return simple_enum::adl_info{visit_e::beyond_numbers, visit_e::added}; }

/// False when the search ends: a state was not kept and the ones after it would not be kept either.
[[nodiscard]]
constexpr auto goes_on(visit_e visit) noexcept -> bool
  { return visit != visit_e::beyond_states and visit != visit_e::beyond_numbers; }

/// The largest number of elements in one block of the states, of their parents or of their events.
inline constexpr std::size_t states_in_block{4096};
/// The largest size of the elements in one block. The memory of a block is reserved with its first element: without
/// this limit one state of 64 KiB would reserve 256 MiB.
inline constexpr std::size_t bytes_in_block{std::size_t{1024} * 1024U};

/// The number of elements in one block. An element larger than `bytes_in_block` has a block of its own.
template<std::copyable type>
inline constexpr std::size_t elements_in_block{
  std::clamp(bytes_in_block / sizeof(type), std::size_t{1}, states_in_block)
};

/// The states found breadth-first and the shortest way to each of them. Every state is kept whole: with a hash alone a
/// collision would hide a state. The order depends only on the order of the calls, never on the hash.
/// A state has a number, its place in the order of the discovery. So the states are the queue of the search too, and
/// the states of one depth lie next to each other: the depth is not kept for every state. `number_type` limits the
/// number of states; the tests take a small one. Exceptions of the model and std::bad_alloc go to the public function
/// that runs the search. The search cannot go on after an exception.
template<concepts::model model_type, std::unsigned_integral number_type = uint32_t>
class state_search_t
  {
  static_assert(sizeof(number_type) < sizeof(uint64_t), "the count of all numbers fits in uint64_t");

public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;
  /// Public for the tests: they check the size of the blocks that are used.
  using states_t = block_sequence_t<state_t, elements_in_block<state_t>>;

private:
  /// A state that is looked for, with the number that it gets when it is new.
  struct candidate_t
    {
    state_t const * state;
    number_type number;

    explicit operator number_type() const noexcept { return number; }
    };

  struct hash_t
    {
    using is_transparent = void;

    states_t const * states;

    [[nodiscard]]
    auto operator()(number_type number) const -> std::size_t
      { return hash_of(states->at(number)); }

    [[nodiscard]]
    auto operator()(candidate_t candidate) const -> std::size_t
      { return hash_of(*candidate.state); }
    };

  struct equal_t
    {
    using is_transparent = void;

    states_t const * states;

    /// Every state is kept once, so different numbers are different states.
    [[nodiscard]]
    auto operator()(number_type first, number_type second) const noexcept -> bool
      { return first == second; }

    [[nodiscard]]
    auto operator()(candidate_t candidate, number_type number) const -> bool
      { return *candidate.state == states->at(number); }
    };

  // In 64 bits also where std::size_t has 32: all numbers of uint32_t are one more than its largest value.
  static constexpr uint64_t number_count{uint64_t{std::numeric_limits<number_type>::max()} + 1U};

  limits_t limits_;
  states_t states_;
  // Without the initial states, which have the first numbers.
  block_sequence_t<number_type, elements_in_block<number_type>> parents_;
  block_sequence_t<event_t, elements_in_block<event_t>> events_;
  // The numbers of the states; `states_` stands before it, because the hash reads the states.
  boost::unordered_flat_set<number_type, hash_t, equal_t> visited_;
  std::optional<reached_limit_t> limit_;
  std::size_t initial_count_{};
  /// The number of the next state to expand.
  std::size_t next_{};
  /// The depth of the state that is expanded and the end of the states of this depth.
  std::size_t layer_depth_{};
  std::size_t layer_end_{};
  std::size_t depth_{};
  bool out_of_numbers_{};

public:
  explicit state_search_t(limits_t limits);
  state_search_t(state_search_t const &) = delete;
  state_search_t(state_search_t &&) = delete;
  auto operator=(state_search_t const &) -> state_search_t & = delete;
  auto operator=(state_search_t &&) -> state_search_t & = delete;
  ~state_search_t() = default;

  /// All initial states are visited before the first call of `next`.
  [[nodiscard]]
  auto visit_initial(state_t const & state) -> visit_e;
  /// The state that the event leads to from the last state given by `next`.
  [[nodiscard]]
  auto visit(state_t const & state, event_t const & event) -> visit_e;

  /// The next state to expand, nothing when there is none.
  [[nodiscard]]
  auto next() noexcept -> std::optional<number_type>;

  /// The state added last. There must be one.
  [[nodiscard]]
  auto last_added() const noexcept -> number_type
    { return number_type(states() - 1U); }

  /// A kept state. Its address is stable to the end of the search, also while other states are added.
  [[nodiscard]]
  auto state_of(number_type number) const noexcept [[clang::lifetimebound]] -> state_t const &
    { return states_.at(number); }

  /// The shortest way to the state and then `last_event`, when there is one.
  [[nodiscard]]
  auto trace_to(model_type const & model, number_type number, std::optional<event_t> const & last_event) const
    -> trace_t<model_type>;

  [[nodiscard]]
  auto states() const noexcept -> std::size_t
    { return states_.size(); }

  /// The longest of the shortest ways to a state.
  [[nodiscard]]
  auto depth() const noexcept -> std::size_t
    { return depth_; }

  /// The last limit that kept a state out.
  [[nodiscard]]
  auto limit() const noexcept -> std::optional<reached_limit_t>
    { return limit_; }

  /// A state was not kept, because all numbers are used: the search has no result.
  [[nodiscard]]
  auto is_out_of_numbers() const noexcept -> bool
    { return out_of_numbers_; }

private:
  /// Keeps a new state when the limits allow it.
  [[nodiscard]]
  auto visit_at(state_t const & state, std::size_t depth) -> visit_e;
  /// Why a new state of this depth cannot be kept, `added` when it can.
  [[nodiscard]]
  auto result_for_new(std::size_t depth) const noexcept -> visit_e;
  /// Remembers why a new state was not kept.
  void refuse(visit_e reason);
  };

template<concepts::model model_type, std::unsigned_integral number_type>
state_search_t<model_type, number_type>::state_search_t(limits_t limits) :
    limits_{limits},
    visited_{0U, hash_t{.states = &states_}, equal_t{.states = &states_}}
  {
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto state_search_t<model_type, number_type>::visit_initial(state_t const & state) -> visit_e
  {
  auto const result{visit_at(state, 0U)};
  initial_count_ = states();
  layer_end_ = states();
  return result;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto state_search_t<model_type, number_type>::visit(state_t const & state, event_t const & event) -> visit_e
  {
  auto const result{visit_at(state, layer_depth_ + 1U)};
  if(result == visit_e::added)
    {
    parents_.append(number_type(next_ - 1U));
    events_.append(event);
    }
  return result;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto state_search_t<model_type, number_type>::visit_at(state_t const & state, std::size_t depth) -> visit_e
  {
  candidate_t const candidate{.state = &state, .number = number_type(states())};
  auto const result{result_for_new(depth)};
  if(result != visit_e::added)
    {
    if(visited_.contains(candidate))
      return visit_e::known;
    refuse(result);
    return result;
    }

  // One search in the set and one hash for a known and for a new state. The number comes before the state: the set
  // takes the hash of a new number from the candidate and reads only the states of the numbers that it already has.
  if(not visited_.insert(candidate).second)
    return visit_e::known;
  states_.append(state);
  depth_ = depth;
  return visit_e::added;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto state_search_t<model_type, number_type>::result_for_new(std::size_t depth) const noexcept -> visit_e
  {
  if(depth > limits_.max_depth)
    return visit_e::beyond_depth;
  if(states() >= limits_.max_states)
    return visit_e::beyond_states;
  return uint64_t{states()} == number_count ? visit_e::beyond_numbers : visit_e::added;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
void state_search_t<model_type, number_type>::refuse(visit_e reason)
  {
  if(reason == visit_e::beyond_depth)
    limit_ = reached_limit_t{.value = limits_.max_depth, .limit = limit_e::max_depth};
  else if(reason == visit_e::beyond_states)
    limit_ = reached_limit_t{.value = limits_.max_states, .limit = limit_e::max_states};
  else
    out_of_numbers_ = true;
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto state_search_t<model_type, number_type>::next() noexcept -> std::optional<number_type>
  {
  if(next_ == states())
    return std::nullopt;
  if(next_ == layer_end_)
    {
    // All states of the depth before are expanded, so all states of this depth are known.
    ++layer_depth_;
    layer_end_ = states();
    }
  return number_type(next_++);
  }

template<concepts::model model_type, std::unsigned_integral number_type>
auto state_search_t<model_type, number_type>::trace_to(
  model_type const & model, number_type number, std::optional<event_t> const & last_event
) const -> trace_t<model_type>
  {
  std::vector<event_t> events;
  events.reserve(depth_ + 1U);
  if(last_event.has_value())
    events.emplace_back(*last_event);
  std::size_t first{number};
  while(first >= initial_count_)
    {
    std::size_t const index{first - initial_count_};
    events.emplace_back(events_.at(index));
    first = parents_.at(index);
    }

  // The outcomes are not stored; the steps are deterministic, so they are taken again.
  state_t state{states_.at(first)};
  trace_t<model_type> trace{.steps = {}, .initial_state = state};
  trace.steps.reserve(events.size());
  for(event_t const & event: events | std::views::reverse)
    {
    auto result{model.step(state, event)};
    state = result.state;
    trace.steps.push_back({.state = std::move(result.state), .event = event, .outcome = std::move(result.outcome)});
    }
  return trace;
  }
  }  // namespace state_explorer::detail
