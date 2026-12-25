#pragma once

#include <state_explorer/concepts.h>
#include <state_explorer/member_visitor.hpp>
#include <simple_enum/simple_enum.hpp>
#include <glaze/reflection/get_name.hpp>
#include <glaze/reflection/to_tuple.hpp>
#include <boost/container_hash/hash.hpp>
#include <array>
#include <concepts>
#include <cstddef>
#include <format>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

namespace state_explorer
  {
/// The text of a report while it is built.
struct text_buffer_t
  {
  std::string text;
  };

/// Calls `function(name, member)` for every member in the order of the declaration. Its exceptions go to the caller.
template<concepts::structure type, concepts::member_visitor<type> function_type>
void for_each_member(type const & value, function_type const & function)
  {
  // Unused for a structure without members.
  [[maybe_unused]]
  auto const members{glz::to_tie(value)};
  [&]<std::size_t... index>(std::index_sequence<index...>) -> void
  {
    (function(std::get<index>(glz::member_names<type>), glz::get<index>(members)), ...);
  }(std::make_index_sequence<glz::member_names<type>.size()>{});
  }

/// The own `hash_value` of a type comes first, then its members, then boost::hash. Written here because boost::hash
/// reads the members of a structure only from a macro. An exception of an own `hash_value` goes to the caller.
template<concepts::hashable type>
[[nodiscard]]
auto hash_of(type const & value) -> std::size_t
  {
  if constexpr(concepts::own_hash<type>)
    return hash_value(value);
  else if constexpr(concepts::structure<type>)
    {
    std::size_t seed{};
    for_each_member(
      value,
      [&seed](std::string_view, concepts::hashable auto const & member) -> void
      { boost::hash_combine(seed, hash_of(member)); }
    );
    return seed;
    }
  else if constexpr(concepts::optional_value<type>)
    {
    std::size_t seed{};
    boost::hash_combine(seed, value.has_value());
    if(value.has_value())
      boost::hash_combine(seed, hash_of(*value));
    return seed;
    }
  // An element of a map: boost::hash cannot read a structure in it.
  else if constexpr(concepts::pair_value<type>)
    {
    std::size_t seed{};
    boost::hash_combine(seed, hash_of(value.first));
    boost::hash_combine(seed, hash_of(value.second));
    return seed;
    }
  else if constexpr(concepts::unordered_range<type> and not concepts::scalar_range<type>)
    {
    auto const hashes{
      value
      | std::views::transform([](concepts::hashable auto const & element) -> std::size_t { return hash_of(element); })
    };
    return boost::hash_unordered_range(hashes.begin(), hashes.end());
    }
  else if constexpr(std::ranges::input_range<type> and not concepts::scalar_range<type>)
    {
    std::size_t seed{};
    for(auto const & element: value)
      boost::hash_combine(seed, hash_of(element));
    return seed;
    }
  else
    return boost::hash<type>{}(value);
  }

template<concepts::reportable type>
void append_text(text_buffer_t & buffer, type const & value);

/// The text of a value inside another one: a structure without an own formatter in braces. std::bad_alloc goes to the
/// caller.
template<concepts::reportable type>
void append_inner(text_buffer_t & buffer, type const & value)
  {
  constexpr bool in_braces{concepts::structure<type> and not concepts::printable<type>};
  if(in_braces)
    buffer.text += '{';
  append_text(buffer, value);
  if(in_braces)
    buffer.text += '}';
  }

/// `name=value`. std::bad_alloc goes to the caller.
template<concepts::reportable member_type>
void append_member(text_buffer_t & buffer, std::string_view name, member_type const & member)
  {
  buffer.text += name;
  buffer.text += '=';
  append_inner(buffer, member);
  }

/// The name of an enum value, the own formatter of a structure, its members, the value of an optional or `none`,
/// `(first, second)` for a pair that std::format does not know, the elements of a range, std::format.
/// std::bad_alloc goes to the caller.
template<concepts::reportable type>
void append_text(text_buffer_t & buffer, type const & value)
  {
  if constexpr(simple_enum::bounded_enum<type>)
    buffer.text += simple_enum::enum_name(value);
  else if constexpr(concepts::structure<type> and not concepts::printable<type>)
    {
    std::string_view separator{};
    for_each_member(
      value,
      [&buffer, &separator](std::string_view name, concepts::reportable auto const & member) -> void
      {
        buffer.text += separator;
        append_member(buffer, name, member);
        separator = " ";
      }
    );
    }
  else if constexpr(concepts::optional_value<type>)
    {
    if(value.has_value())
      append_text(buffer, *value);
    else
      buffer.text += "none";
    }
  else if constexpr(concepts::pair_value<type> and not concepts::printable<type>)
    {
    buffer.text += '(';
    append_inner(buffer, value.first);
    buffer.text += ", ";
    append_inner(buffer, value.second);
    buffer.text += ')';
    }
  else if constexpr(std::ranges::input_range<type> and not std::convertible_to<type const &, std::string_view>)
    {
    buffer.text += '[';
    std::string_view separator{};
    for(auto const & element: value)
      {
      buffer.text += separator;
      append_text(buffer, element);
      separator = ", ";
      }
    buffer.text += ']';
    }
  else
    std::format_to(std::back_inserter(buffer.text), "{}", value);
  }
  }  // namespace state_explorer
