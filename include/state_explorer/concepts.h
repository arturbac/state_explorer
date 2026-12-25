#pragma once

#include <state_explorer/rules.h>
#include <simple_enum/simple_enum.hpp>
#include <boost/container_hash/hash.hpp>
#include <concepts>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <type_traits>

namespace state_explorer::concepts
  {
/// A plain structure: the reflection of glaze reads its members.
template<typename type>
concept structure = std::is_class_v<type> and std::is_aggregate_v<type> and not std::ranges::range<type>;

template<typename type>
concept scalar_range = std::ranges::input_range<type> and std::is_scalar_v<std::ranges::range_value_t<type>>;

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
/// optional by its value, or a formatter.
template<typename type>
concept reportable = simple_enum::bounded_enum<type> or structure<type> or optional_value<type>
                     or std::ranges::input_range<type> or printable<type>;

template<typename type>
concept state = std::copyable<type> and std::equality_comparable<type> and hashable<type> and reportable<type>;

template<typename type>
concept outcome = std::copyable<type> and std::equality_comparable<type> and reportable<type>;

/// An event with parameters names its kind; the kind is a bounded enum, so the list of kinds is complete.
template<typename type>
concept event_with_kind
  = requires(type const & event) { requires simple_enum::bounded_enum<std::remove_cvref_t<decltype(event.kind())>>; };

template<typename type>
concept event = std::copyable<type> and reportable<type> and (simple_enum::bounded_enum<type> or event_with_kind<type>);

template<typename range, typename value>
concept range_of = std::ranges::input_range<range> and std::same_as<std::ranges::range_value_t<range>, value>;

/// The events are all values of the enum, narrowed by `possible`.
template<typename type>
concept has_possible = simple_enum::bounded_enum<typename type::event_t>
                       and requires(type const & model, type::state_t const & state, type::event_t const & event) {
                             { model.possible(state, event) } -> std::same_as<bool>;
                           };

/// The model lists the events of a state itself, in a fixed order.
template<typename type>
concept has_events = requires(type const & model, type::state_t const & state) {
  { model.events(state) } -> range_of<typename type::event_t>;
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
    and (has_possible<type> != has_events<type>)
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
