#include <state_explorer/to_text.hpp>
#include <algorithm>
#include <functional>
#include <ranges>

namespace state_explorer::detail
  {
namespace
  {
  [[nodiscard]]
  auto separator_before(std::size_t column, bool is_initial) noexcept -> std::string_view
    {
    switch(column)
      {
      case 0:
      case 2:  return "  ";
      case 1:  return is_initial ? "    " : " -> ";
      default: return " ";
      }
    }
  }  // namespace

auto column_widths(std::span<cells_t const> table) -> std::vector<std::size_t>
  {
  std::vector<std::size_t> widths;
  for(cells_t const & cells: table)
    {
    widths.resize(std::max(widths.size(), cells.size()));
    for(auto && [width, cell]: std::views::zip(widths, cells))
      width = std::max(width, cell.size());
    }
  return widths;
  }

void append_table(text_buffer_t & buffer, std::span<cells_t const> table)
  {
  std::vector<std::size_t> const widths{column_widths(table)};
  // An upper bound for the number, the separators and the end of a line without the space between the members.
  constexpr std::size_t line_overhead{12};
  buffer.text.reserve(
    buffer.text.size()
    + table.size() * (std::ranges::fold_left(widths, line_overhead + widths.size(), std::plus<std::size_t>{}))
  );
  for(auto const [number, cells]: std::views::enumerate(table))
    {
    std::format_to(std::back_inserter(buffer.text), "{:>3}", number);
    for(auto const [column, cell, width]: std::views::zip(std::views::iota(std::size_t{}), cells, widths))
      {
      buffer.text += separator_before(column, number == 0);
      buffer.text += cell;
      if(column + 1U != cells.size())
        buffer.text.append(width - cell.size(), ' ');
      }
    buffer.text += '\n';
    }
  }

void append_rule_use(text_buffer_t & buffer, rule_use_t const & use, verdict_e verdict)
  {
  if(use.uses == 0U)
    buffer.text += "WARNING: ";
  std::format_to(
    std::back_inserter(buffer.text),
    "rule \"{}\": applied in {} {}s",
    use.name,
    use.uses,
    simple_enum::enum_name(use.scope)
  );
  if(use.uses == 0U)
    buffer.text
      += verdict == verdict_e::complete ? ", it checked nothing" : " of the explored part, it checked nothing";
  buffer.text += '\n';
  }

auto headline(verdict_e verdict, std::string_view broken_rule, std::optional<reached_limit_t> const & limit)
  -> std::string
  {
  switch(verdict)
    {
    case verdict_e::complete:  return "COMPLETE";
    case verdict_e::violation: return std::format("VIOLATION: {}", broken_rule);
    case verdict_e::deadlock:  return "DEADLOCK";
    case verdict_e::bounded:
      return limit.has_value() ? std::format("BOUNDED: {} {}", simple_enum::enum_name(limit->limit), limit->value)
                               : "BOUNDED";
    }
  std::unreachable();
  }

auto headline(comparison_e verdict, std::optional<compared_e> different, std::optional<reached_limit_t> const & limit)
  -> std::string
  {
  switch(verdict)
    {
    case comparison_e::match: return "MATCH";
    case comparison_e::match_bounded:
      return limit.has_value() ? std::format("MATCH BOUNDED: {} {}", simple_enum::enum_name(limit->limit), limit->value)
                               : "MATCH BOUNDED";
    case comparison_e::difference:
      return different.has_value() ? std::format("DIFFERENCE: {}", simple_enum::enum_name(*different)) : "DIFFERENCE";
    }
  std::unreachable();
  }
  }  // namespace state_explorer::detail
