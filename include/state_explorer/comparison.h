#pragma once

#include <state_explorer/concepts.h>
#include <state_explorer/report.h>
#include <simple_enum/simple_enum.hpp>
#include <simple_enum/std_format.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

namespace state_explorer
  {
enum struct comparison_e : uint8_t
  {
  match,
  match_bounded,
  difference
  };

consteval auto adl_enum_bounds(comparison_e)
  { return simple_enum::adl_info{comparison_e::match, comparison_e::difference}; }

/// What is compared after every step.
enum struct compared_e : uint8_t
  {
  outcome,
  observation
  };

consteval auto adl_enum_bounds(compared_e)
  { return simple_enum::adl_info{compared_e::outcome, compared_e::observation}; }

/// What a comparison counts.
enum struct unit_e : uint8_t
  {
  transitions,
  paths
  };

consteval auto adl_enum_bounds(unit_e) { return simple_enum::adl_info{unit_e::transitions, unit_e::paths}; }

/// Both limits are always given by the caller. The number of paths grows very fast with their length.
struct path_limits_t
  {
  std::size_t max_length;
  std::size_t max_paths;
  };

/// The two values that differ. `compared` keeps the types apart when an outcome and an observation have one type.
template<compared_e compared, concepts::outcome type>
struct values_t
  {
  type model;
  type code;
  };

template<concepts::observed_model model_type>
using outcome_values_t = values_t<compared_e::outcome, typename model_type::outcome_t>;

template<concepts::observed_model model_type>
using observation_values_t = values_t<compared_e::observation, typename model_type::observation_t>;

/// The difference does not tell whether the model or the code is wrong.
template<concepts::observed_model model_type>
struct difference_t
  {
  /// The steps of the model; the last one is the step that differs. Without steps the initial observation differs.
  trace_t<model_type> trace;
  std::variant<outcome_values_t<model_type>, observation_values_t<model_type>> values;
  };

/// The result of a comparison. It covers only the compared sequences and what is in the outcome and the observation.
template<concepts::observed_model model_type>
struct comparison_report_t
  {
  /// Present only for the verdict `difference`.
  std::optional<difference_t<model_type>> difference;
  /// Present only for the verdict `match_bounded`.
  std::optional<reached_limit_t> limit;
  /// The number of units without a difference.
  std::size_t compared{};
  /// The length of the longest sequence without a difference.
  std::size_t longest{};
  unit_e unit{unit_e::paths};
  /// An empty report must not say `match`.
  comparison_e verdict{comparison_e::match_bounded};
  };
  }  // namespace state_explorer
