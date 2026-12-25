#pragma once

#include <state_explorer/reflect.hpp>
#include <state_explorer/report.h>
#include <boost/unordered/unordered_node_map.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace state_explorer::detail
  {
/// What happened to a state that a step leads to.
enum struct visit_e : uint8_t
  {
  added,
  known,
  /// Not kept; the search goes on with the states of the allowed depth.
  beyond_depth,
  /// Not kept; the search ends.
  beyond_states
  };

consteval auto adl_enum_bounds(visit_e) { return simple_enum::adl_info{visit_e::added, visit_e::beyond_states}; }

/// The states found breadth-first and the shortest way to each of them. Every state is kept whole: with a hash alone a
/// collision would hide a state. The order depends only on the order of the calls, never on the hash.
/// Exceptions of the model and std::bad_alloc go to the public function that runs the search.
template<concepts::model model_type>
class state_search_t
  {
public:
  using state_t = model_type::state_t;
  using event_t = model_type::event_t;

private:
  struct node_t;

public:
  using entry_t = std::pair<state_t const, node_t>;

  struct visit_t
    {
    /// Null for a state that is not kept.
    entry_t const * entry;
    visit_e result;
    };

private:
  struct node_t
    {
    entry_t const * parent;
    std::size_t depth;
    std::optional<event_t> event;
    };

  struct hash_t
    {
    [[nodiscard]]
    auto operator()(state_t const & state) const -> std::size_t
      { return hash_of(state); }
    };

  limits_t limits_;
  // The address of an entry is stable in a node map; `parent` and `pending_` rely on it.
  boost::unordered_node_map<state_t, node_t, hash_t> visited_;
  std::deque<entry_t const *> pending_;
  std::optional<reached_limit_t> limit_;
  std::size_t depth_{};

public:
  explicit state_search_t(limits_t limits);
  state_search_t(state_search_t const &) = delete;
  state_search_t(state_search_t &&) = delete;
  auto operator=(state_search_t const &) -> state_search_t & = delete;
  auto operator=(state_search_t &&) -> state_search_t & = delete;
  ~state_search_t() = default;

  [[nodiscard]]
  auto visit_initial(state_t const & state) [[clang::lifetimebound]] -> visit_t;
  [[nodiscard]]
  auto visit(state_t const & state, entry_t const & parent, event_t const & event) [[clang::lifetimebound]] -> visit_t;

  /// The next state to expand, null when there is none.
  [[nodiscard]]
  auto next() [[clang::lifetimebound]] -> entry_t const *;

  /// The shortest way to the entry and then `last_event`, when there is one.
  [[nodiscard]]
  auto trace_to(model_type const & model, entry_t const & entry, std::optional<event_t> const & last_event) const
    -> trace_t<model_type>;

  [[nodiscard]]
  auto states() const noexcept -> std::size_t
    { return visited_.size(); }

  /// The longest of the shortest ways to a state.
  [[nodiscard]]
  auto depth() const noexcept -> std::size_t
    { return depth_; }

  /// The last limit that kept a state out.
  [[nodiscard]]
  auto limit() const noexcept -> std::optional<reached_limit_t>
    { return limit_; }

private:
  [[nodiscard]]
  auto visit_node(state_t const & state, node_t const & node) [[clang::lifetimebound]] -> visit_t;
  };

template<concepts::model model_type>
state_search_t<model_type>::state_search_t(limits_t limits) : limits_{limits}
  {
  }

template<concepts::model model_type>
auto state_search_t<model_type>::visit_initial(state_t const & state) -> visit_t
  { return visit_node(state, node_t{.parent = nullptr, .depth = 0U, .event = std::nullopt}); }

template<concepts::model model_type>
auto state_search_t<model_type>::visit(state_t const & state, entry_t const & parent, event_t const & event) -> visit_t
  { return visit_node(state, node_t{.parent = &parent, .depth = parent.second.depth + 1U, .event = event}); }

template<concepts::model model_type>
auto state_search_t<model_type>::visit_node(state_t const & state, node_t const & node) -> visit_t
  {
  if(node.depth > limits_.max_depth)
    {
    if(auto const known{visited_.find(state)}; known != visited_.end())
      return {.entry = &*known, .result = visit_e::known};
    limit_ = reached_limit_t{.value = limits_.max_depth, .limit = limit_e::max_depth};
    return {.entry = nullptr, .result = visit_e::beyond_depth};
    }

  auto const [position, added]{visited_.try_emplace(state, node)};
  if(not added)
    return {.entry = &*position, .result = visit_e::known};
  if(visited_.size() > limits_.max_states)
    {
    visited_.erase(position);
    limit_ = reached_limit_t{.value = limits_.max_states, .limit = limit_e::max_states};
    return {.entry = nullptr, .result = visit_e::beyond_states};
    }

  entry_t const & entry{*position};
  depth_ = std::max(depth_, node.depth);
  pending_.push_back(&entry);
  return {.entry = &entry, .result = visit_e::added};
  }

template<concepts::model model_type>
auto state_search_t<model_type>::next() -> entry_t const *
  {
  if(pending_.empty())
    return nullptr;
  entry_t const * const entry{pending_.front()};
  pending_.pop_front();
  return entry;
  }

template<concepts::model model_type>
auto state_search_t<model_type>::trace_to(
  model_type const & model, entry_t const & entry, std::optional<event_t> const & last_event
) const -> trace_t<model_type>
  {
  std::vector<event_t> events;
  events.reserve(entry.second.depth + 1U);
  if(last_event.has_value())
    events.emplace_back(*last_event);
  entry_t const * first{&entry};
  // Only an initial state has no event, and only it has no parent.
  for(; first->second.event.has_value(); first = first->second.parent)
    events.emplace_back(*first->second.event);

  // The outcomes are not stored; the steps are deterministic, so they are taken again.
  trace_t<model_type> trace{.steps = {}, .initial_state = first->first};
  trace.steps.reserve(events.size());
  state_t state{first->first};
  for(event_t const & event: events | std::views::reverse)
    {
    auto result{model.step(state, event)};
    state = result.state;
    trace.steps.push_back({.state = std::move(result.state), .event = event, .outcome = std::move(result.outcome)});
    }
  return trace;
  }
  }  // namespace state_explorer::detail
