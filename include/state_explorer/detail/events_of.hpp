#pragma once

#include <state_explorer/concepts.h>
#include <simple_enum/ranges_views.hpp>
#include <small_vectors/detail/lifetime.h>
#include <ranges>

namespace state_explorer::detail
  {
/// The events possible in a state, in a fixed order. The result refers to the model and to the state. An exception of
/// the model goes to the caller of the search.
template<concepts::model model_type>
  requires concepts::has_possible<model_type>
[[nodiscard]]
constexpr auto events_of(
  model_type const & model [[clang::lifetimebound]], typename model_type::state_t const & state [[clang::lifetimebound]]
) -> concepts::range_of<typename model_type::event_t> auto
  {
  // The analysis of clang cannot follow the references in the predicate of a view, so it is told about them.
  using small_vectors::detail::tied_to;
  return tied_to(
    model,
    tied_to(
      state,
      simple_enum::enum_enumerations<typename model_type::event_t>()
        | std::views::filter(
          [&model, &state](model_type::event_t event) -> bool { return model.possible(state, event); }
        )
    )
  );
  }

/// The model lists the events itself and the list has its own elements. It is returned as the model made it, without a
/// move: the move can throw or be deleted. An exception of the model goes to the caller of the search.
template<concepts::model model_type>
  requires concepts::has_events<model_type>
[[nodiscard]]
constexpr auto events_of(model_type const & model, typename model_type::state_t const & state)
  -> concepts::range_of<typename model_type::event_t> auto
  { return model.events(state); }

/// The model gives a view of the events. Only the model knows whether it refers to the model or to the state, so both
/// must live as long as the result. An exception of the model goes to the caller of the search.
template<concepts::model model_type>
  requires concepts::has_view_of_events<model_type>
[[nodiscard]]
constexpr auto events_of(
  model_type const & model [[clang::lifetimebound]], typename model_type::state_t const & state [[clang::lifetimebound]]
) -> concepts::range_of<typename model_type::event_t> auto
  {
  // The analysis of clang does not see what the view of the model refers to, so it is told about both.
  using small_vectors::detail::tied_to;
  return tied_to(model, tied_to(state, model.events(state)));
  }
  }  // namespace state_explorer::detail
