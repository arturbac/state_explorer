#pragma once

#include <state_explorer/concepts.h>
#include <glaze/reflection/get_name.hpp>
#include <glaze/reflection/to_tuple.hpp>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <utility>

namespace state_explorer::concepts
  {
namespace detail
  {
  template<typename function_type, structure type, std::size_t... index>
  consteval auto visits_members(std::index_sequence<index...>) -> bool
    {
    return (
      std::invocable<
        function_type const &,
        std::string_view,
        decltype(glz::get<index>(glz::to_tie(std::declval<type const &>())))>
      and ...
    );
    }
  }  // namespace detail

/// A function that takes the name and the value of every member of the structure.
template<typename function_type, typename type>
concept member_visitor
  = structure<type>
    and detail::visits_members<function_type, type>(std::make_index_sequence<glz::member_names<type>.size()>{});
  }  // namespace state_explorer::concepts
