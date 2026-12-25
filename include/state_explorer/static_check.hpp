#pragma once

#include <state_explorer/detail/static_search.hpp>
#include <array>
#include <charconv>
#include <cstddef>
#include <limits>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace state_explorer
  {
namespace detail
  {
  /// The text of the message while it is built.
  struct static_text_t
    {
    std::vector<char> characters;

    constexpr void append(std::string_view part) { characters.append_range(part); }
    };

  constexpr void append_number(static_text_t & text, std::size_t number)
    {
    std::array<char, std::numeric_limits<std::size_t>::digits10 + 1> digits{};
    auto const * const end{std::to_chars(digits.data(), std::to_address(digits.end()), number).ptr};
    text.append(std::string_view{digits.data(), end});
    }

  template<simple_enum::bounded_enum kind_type>
  constexpr void append_events(static_text_t & text, std::vector<kind_type> const & events)
    {
    if(events.empty())
      {
      text.append("; in an initial state");
      return;
      }
    std::string_view separator{"; events: "};
    for(kind_type const event: events)
      {
      text.append(separator);
      text.append(simple_enum::enum_name(event));
      separator = " -> ";
      }
    }
  }  // namespace detail

/// Checks a small model, up to about 100 states, in a constant expression; the functions and the rules of the model
/// must be constexpr. True only when every state was visited, no rule is broken, there is no deadlock and every rule
/// applied at least once: the compiler has no place for a warning, so a rule that checked nothing and a reached limit
/// give false. Not noexcept: at run time an exception of the model and std::bad_alloc go to the caller.
template<concepts::model model_type>
[[nodiscard]]
constexpr auto is_checked(model_type const & model, limits_t limits) -> bool
  { return detail::static_search_t<model_type>{model, limits}.run().finding == detail::finding_e::checked; }

/// The reason why `is_checked` is false, for the message of static_assert; empty for a checked model. A vector, because
/// clang 22 does not evaluate the constructor of std::string from libstdc++ 16 there. Exceptions as in `is_checked`.
template<concepts::model model_type>
[[nodiscard]]
constexpr auto why_not_checked(model_type const & model, limits_t limits) -> std::vector<char>
  {
  using detail::finding_e;
  auto const result{detail::static_search_t<model_type>{model, limits}.run()};
  detail::static_text_t text{};
  switch(result.finding)
    {
    case finding_e::checked: break;
    case finding_e::violation:
      text.append("violation: ");
      text.append(result.rule);
      detail::append_events(text, result.events);
      break;
    case finding_e::deadlock:
      text.append("deadlock");
      detail::append_events(text, result.events);
      break;
    case finding_e::max_states_reached:
      text.append("bounded: max_states ");
      detail::append_number(text, limits.max_states);
      break;
    case finding_e::max_depth_reached:
      text.append("bounded: max_depth ");
      detail::append_number(text, limits.max_depth);
      break;
    case finding_e::rule_not_used:
      text.append("the rule never applied: ");
      text.append(result.rule);
      break;
    case finding_e::rule_without_holds:
      text.append("a rule without holds: ");
      text.append(result.rule);
      break;
    case finding_e::no_states_allowed: text.append("invalid limits: max_states 0"); break;
    case finding_e::no_initial_states: text.append("no initial states"); break;
    }
  return std::move(text.characters);
  }
  }  // namespace state_explorer
