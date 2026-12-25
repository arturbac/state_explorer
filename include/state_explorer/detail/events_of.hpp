#pragma once

#include <state_explorer/concepts.h>
#include <simple_enum/ranges_views.hpp>
#include <ranges>

namespace state_explorer::detail
  {
/// The events possible in a state, in a fixed order. The result refers to the model and to the state.
template<concepts::model model_type>
[[nodiscard]]
constexpr auto events_of(
  model_type const & model [[clang::lifetimebound]], typename model_type::state_t const & state [[clang::lifetimebound]]
) -> concepts::range_of<typename model_type::event_t> auto
  {
  if constexpr(concepts::has_events<model_type>)
    return model.events(state);
  else
    return simple_enum::enum_enumerations<typename model_type::event_t>()
           | std::views::filter(
             [&model, &state](model_type::event_t event) -> bool { return model.possible(state, event); }
           );
  }
  }  // namespace state_explorer::detail
