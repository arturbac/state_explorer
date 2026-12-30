#pragma once

#include <state_explorer/rules.h>
#include <simple_enum/enum_index.hpp>
#include <simple_enum/ranges_views.hpp>
#include <simple_enum/simple_enum.hpp>
#include <boost/container_hash/hash.hpp>
#include <boost/container_hash/is_unordered_range.hpp>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace state_explorer::concepts
  {
/// A plain structure: the reflection of glaze reads its members.
template<typename type>
concept structure = std::is_class_v<type> and std::is_aggregate_v<type> and not std::ranges::range<type>;

template<typename type>
concept scalar_range = std::ranges::input_range<type> and std::is_scalar_v<std::ranges::range_value_t<type>>;

/// Equal values can give their elements in a different order.
template<typename type>
concept unordered_range = std::ranges::input_range<type> and boost::container_hash::is_unordered_range<type>::value;

template<typename type>
concept pair_value = requires {
  typename type::first_type;
  typename type::second_type;
} and std::same_as<type, std::pair<typename type::first_type, typename type::second_type>>;

template<typename type>
concept own_hash = requires(type const & value) {
  { hash_value(value) } -> std::convertible_to<std::size_t>;
};

/// std::format has no formatter for it and boost::hash does not read the members of its value.
template<typename type>
concept optional_value
  = requires { typename type::value_type; } and std::same_as<type, std::optional<typename type::value_type>>;

/// boost::hash takes every type and fails in its body; boost::hash_value names the types it knows.
template<typename type>
concept boost_hash = requires(type const & value) {
  { boost::hash_value(value) } -> std::same_as<std::size_t>;
};

/// The members and the elements are checked where they are hashed.
template<typename type>
concept hashable
  = own_hash<type> or structure<type> or optional_value<type> or std::ranges::input_range<type> or boost_hash<type>;

/// std::format can print the value. Wider than std::formattable, which refuses a formatter written only for
/// std::format_context; such a formatter would be passed over without a word.
template<typename type>
concept printable
  = std::default_initializable<std::formatter<type, char>>
    and requires(std::formatter<type, char> const & formatter, type const & value, std::format_context & context) {
          { formatter.format(value, context) } -> std::same_as<std::format_context::iterator>;
        };

/// A value that a report can show: an enum by its name, a structure by its members, a range by its elements, an
/// optional by its value, a pair by its two values, or a formatter.
template<typename type>
concept reportable = simple_enum::bounded_enum<type> or structure<type> or optional_value<type> or pair_value<type>
                     or std::ranges::input_range<type> or printable<type>;

template<typename type>
concept state = std::copyable<type> and std::equality_comparable<type> and hashable<type> and reportable<type>;

template<typename type>
concept outcome = std::copyable<type> and std::equality_comparable<type> and reportable<type>;

namespace detail
  {
  /// The view of simple_enum counts from the first value to one after the last: the last value must have a successor in
  /// the underlying type, and a gap would give a value that is not in the enum. A value outside the bounds of
  /// `adl_enum_bounds` is not visible here.
  template<simple_enum::bounded_enum type>
  consteval auto lists_every_value() -> bool
    {
    using underlying_t = std::underlying_type_t<type>;
    if(std::to_underlying(simple_enum::limits::max<type>()) == std::numeric_limits<underlying_t>::max())
      return false;
    return std::ranges::all_of(
      simple_enum::enum_enumerations<type>(),
      [](type value) -> bool { return simple_enum::is_valid_enumeration_value_v(value); }
    );
    }

  struct possible_name_t
    {
    int possible;
    };

  struct events_name_t
    {
    int events;
    };

  /// The name `possible` is ambiguous here when the model has a member of this name, whatever its form or access.
  template<typename type>
  struct possible_probe_t : type, possible_name_t
    {
    };

  /// The same for the name `events`.
  template<typename type>
  struct events_probe_t : type, events_name_t
    {
    };
  }  // namespace detail

/// A bounded enum whose values can be listed: without gaps, and the last one is not the largest value of the underlying
/// type, so the type is not `bool`. The bounds must name the first and the last value of the enum: this is not checked.
template<typename type>
concept enum_without_gaps = simple_enum::bounded_enum<type> and detail::lists_every_value<type>();

/// An event with parameters names its kind; the kind is an enum without gaps, so the list of kinds is complete.
template<typename type>
concept event_with_kind
  = requires(type const & event) { requires enum_without_gaps<std::remove_cvref_t<decltype(event.kind())>>; };

template<typename type>
concept event = std::copyable<type> and reportable<type> and (enum_without_gaps<type> or event_with_kind<type>);

template<typename range, typename value>
concept range_of = std::ranges::input_range<range> and std::same_as<std::ranges::range_value_t<range>, value>;

/// The events are all values of the enum, narrowed by `possible`.
template<typename type>
concept has_possible = enum_without_gaps<typename type::event_t>
                       and requires(type const & model, type::state_t const & state, type::event_t const & event) {
                             { model.possible(state, event) } -> std::same_as<bool>;
                           };

/// The model lists the events of a state itself, in a fixed order.
template<typename type>
concept has_events = requires(type const & model, type::state_t const & state) {
  { model.events(state) } -> range_of<typename type::event_t>;
};

/// The list of the model is a view: it can refer to the model or to the state. A view whose move can throw is left out:
/// it must not go through a function that is `noexcept`.
template<typename type>
concept has_view_of_events = has_events<type> and requires(type const & model, type::state_t const & state) {
  requires std::ranges::view<std::remove_cvref_t<decltype(model.events(state))>>;
  requires std::is_nothrow_move_constructible_v<std::remove_cvref_t<decltype(model.events(state))>>;
};

/// The model has a function `possible`, also one that the tool cannot use.
template<typename type>
concept calls_possible
  = requires(type & model, type::state_t & state, type::event_t & event) { model.possible(state, event); };

/// The model has a function `events`, also one that the tool cannot use.
template<typename type>
concept calls_events = requires(type & model, type::state_t & state) { model.events(state); };

/// The model has a member `possible`, also with other arguments or private. Nothing can derive from a `final` model, so
/// only the call is checked there.
template<typename type>
concept names_possible = calls_possible<type> or (std::is_class_v<type> and not std::is_final_v<type> and not requires {
                           &detail::possible_probe_t<type>::possible;
                         });

/// The model has a member `events`, also with other arguments or private; a `final` model as in `names_possible`.
template<typename type>
concept names_events = calls_events<type> or (std::is_class_v<type> and not std::is_final_v<type> and not requires {
                         &detail::events_probe_t<type>::events;
                       });

/// Exactly one of the two functions: a second one would be passed over without a word.
template<typename type>
concept one_source_of_events
  = (has_possible<type> and not names_events<type>) or (has_events<type> and not names_possible<type>);

/// The state of a rule during a search, with the number of its uses.
template<typename type>
concept counts_uses = requires(type & count) {
  { (count.uses) } -> std::same_as<std::size_t &>;
};

/// A rule whose predicates take these arguments.
template<typename rule_type, typename... argument_types>
concept rule_for = requires(rule_type const & rule, argument_types const &... arguments) {
  { rule.applies(arguments...) } -> std::same_as<bool>;
    { rule.holds(arguments...) } -> std::same_as<bool>;
};

template<typename rules, typename type>
concept step_rules_of
  = std::same_as<rules, no_step_rules_t>
    or range_of<rules, step_rule_t<typename type::state_t, typename type::event_t, typename type::outcome_t>>;

template<typename type>
concept model
  = state<typename type::state_t> and event<typename type::event_t> and outcome<typename type::outcome_t>
    and one_source_of_events<type>
    and requires(type const & model, type::state_t const & state, type::event_t const & event) {
          { model.initial_states() } -> range_of<typename type::state_t>;
            { model.step(state, event) } -> std::same_as<step_t<typename type::state_t, typename type::outcome_t>>;
              { model.is_final(state) } -> std::same_as<bool>;
              requires range_of<std::remove_cvref_t<decltype(model.state_rules)>, state_rule_t<typename type::state_t>>;
            requires step_rules_of<std::remove_cvref_t<decltype(model.step_rules)>, type>;
        };

/// The part of a state that is compared with the code; it has the same needs as an outcome.
template<typename type>
concept observation = outcome<type>;

/// A model that can be compared with code: it also says what is seen of a state.
template<typename type>
concept observed_model = model<type> and observation<typename type::observation_t>
                         and requires(type const & model, type::state_t const & state) {
                               { model.observe(state) } -> std::same_as<typename type::observation_t>;
                             };

/// The code under test behind the events of the model.
template<typename type, typename model_type>
concept subject_of = requires(type & subject, model_type::event_t const & event) {
  { subject.apply(event) } -> std::same_as<typename model_type::outcome_t>;
    { subject.observe() } -> std::same_as<typename model_type::observation_t>;
};

/// Makes a new subject from an initial state. A reference is refused: every sequence needs its own subject.
template<typename type, typename model_type>
concept subject_maker_for
  = observed_model<model_type> and std::invocable<type const &, typename model_type::state_t const &>
    and std::is_object_v<std::invoke_result_t<type const &, typename model_type::state_t const &>>
    and subject_of<std::invoke_result_t<type const &, typename model_type::state_t const &>, model_type>;
  }  // namespace state_explorer::concepts
