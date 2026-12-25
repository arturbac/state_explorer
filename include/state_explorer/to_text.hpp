#pragma once

#include <state_explorer/comparison.h>
#include <state_explorer/reflect.hpp>
#include <state_explorer/report.h>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace state_explorer
  {
// The functions of `detail` allocate; std::bad_alloc goes through `to_text` to its caller.
namespace detail
  {
  /// One line of a trace: the event, the outcome and the members of the state.
  using cells_t = std::vector<std::string>;

  [[nodiscard]]
  auto text_of(concepts::reportable auto const & value) -> std::string
    {
    text_buffer_t buffer{};
    append_text(buffer, value);
    return std::move(buffer.text);
    }

  template<concepts::state state_type>
  [[nodiscard]]
  auto state_cells(state_type const & state) -> std::vector<std::string>
    {
    std::vector<std::string> cells;
    if constexpr(concepts::structure<state_type> and not concepts::printable<state_type>)
      for_each_member(
        state,
        [&cells]<concepts::reportable member_type>(std::string_view name, member_type const & member) -> void
        {
          if constexpr(concepts::structure<member_type> and not concepts::printable<member_type>)
            cells.emplace_back(std::format("{}={{{}}}", name, text_of(member)));
          else
            cells.emplace_back(std::format("{}={}", name, text_of(member)));
        }
      );
    else
      cells.emplace_back(text_of(state));
    return cells;
    }

  template<concepts::model model_type>
  [[nodiscard]]
  auto trace_table(trace_t<model_type> const & trace) -> std::vector<cells_t>
    {
    std::vector<cells_t> table;
    table.reserve(trace.steps.size() + 1U);
    table.push_back({std::string{}, std::string{}});
    table.back().append_range(state_cells(trace.initial_state));
    for(auto const & step: trace.steps)
      {
      table.push_back({text_of(step.event), text_of(step.outcome)});
      table.back().append_range(state_cells(step.state));
      }
    return table;
    }

  [[nodiscard]]
  auto column_widths(std::span<cells_t const> table) -> std::vector<std::size_t>;

  /// Appends the numbered lines of the trace with aligned columns.
  void append_table(text_buffer_t & buffer, std::span<cells_t const> table);

  void append_rule_use(text_buffer_t & buffer, rule_use_t const & use, verdict_e verdict);

  /// The first line of a report.
  [[nodiscard]]
  auto headline(verdict_e verdict, std::string_view broken_rule, std::optional<reached_limit_t> const & limit)
    -> std::string;

  /// The first line of a comparison.
  [[nodiscard]]
  auto headline(comparison_e verdict, std::optional<compared_e> different, std::optional<reached_limit_t> const & limit)
    -> std::string;
  }  // namespace detail

/// The report for a person. std::bad_alloc goes to the caller.
template<concepts::model model_type>
[[nodiscard]]
auto to_text(report_t<model_type> const & report) -> std::string
  {
  text_buffer_t buffer{};
  std::format_to(
    std::back_inserter(buffer.text),
    "{}\nstates {}, transitions {}, depth {}\n",
    detail::headline(report.verdict, report.broken_rule, report.limit),
    report.states,
    report.transitions,
    report.depth
  );
  if(report.trace.has_value())
    detail::append_table(buffer, detail::trace_table(*report.trace));
  if(not report.kinds_not_seen.empty())
    {
    buffer.text += "event kinds not seen";
    if(report.verdict != verdict_e::complete)
      buffer.text += " in the explored part";
    buffer.text += ": ";
    append_text(buffer, report.kinds_not_seen);
    buffer.text += '\n';
    }
  for(rule_use_t const & use: report.rule_uses)
    detail::append_rule_use(buffer, use, report.verdict);
  return std::move(buffer.text);
  }

/// The comparison for a person. The trace shows the steps of the model. std::bad_alloc goes to the caller.
template<concepts::observed_model model_type>
[[nodiscard]]
auto to_text(comparison_report_t<model_type> const & report) -> std::string
  {
  std::optional<compared_e> different;
  text_buffer_t values_text{};
  if(report.difference.has_value())
    std::visit(
      [&different,
       &values_text]<compared_e compared, concepts::outcome type>(values_t<compared, type> const & values) -> void
      {
        different = compared;
        values_text.text += "model: ";
        append_text(values_text, values.model);
        values_text.text += "\ncode: ";
        append_text(values_text, values.code);
        values_text.text += '\n';
      },
      report.difference->values
    );

  text_buffer_t buffer{};
  std::format_to(
    std::back_inserter(buffer.text),
    "{}\ncompared without a difference: {} {}, longest sequence {}\n{}",
    detail::headline(report.verdict, different, report.limit),
    report.compared,
    simple_enum::enum_name(report.unit),
    report.longest,
    values_text.text
  );
  if(report.difference.has_value())
    detail::append_table(buffer, detail::trace_table(report.difference->trace));
  return std::move(buffer.text);
  }
  }  // namespace state_explorer
