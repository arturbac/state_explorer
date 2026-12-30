#include "counters_model.hpp"
#include "process_memory.h"
#include <state_explorer/explore.hpp>
#include <simple_enum/enum_cast.hpp>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <print>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

// Measures one exploration of the model of the counters. One process makes one measurement, because the peak of the
// memory never goes down.
namespace benchmark
  {
enum struct state_size_e : uint8_t
  {
  small,
  large,
  medium
  };

consteval auto adl_enum_bounds(state_size_e)
  { return simple_enum::adl_info{state_size_e::small, state_size_e::medium}; }

/// The size limit of a small state and the sizes of a medium and a large one, in bytes.
inline constexpr std::size_t small_limit{32};
inline constexpr std::size_t medium_size{61};
inline constexpr std::size_t large_size{1024};

/// The history that makes a state of `medium_size` or `large_size` together with the counters.
inline constexpr std::size_t medium_history{54};
inline constexpr std::size_t large_history{250};

/// The largest models have 10^6 and 10^7 states.
inline constexpr std::size_t few_counters{6};
inline constexpr std::size_t more_counters{7};

using small_model_t = counters::model_t<uint32_t, few_counters, 0>;
using medium_model_t = counters::model_t<uint8_t, more_counters, medium_history>;
using large_model_t = counters::model_t<uint32_t, few_counters, large_history>;

static_assert(sizeof(small_model_t::state_t) <= small_limit);
static_assert(sizeof(medium_model_t::state_t) == medium_size);
static_assert(sizeof(large_model_t::state_t) == large_size);
static_assert(state_explorer::concepts::model<small_model_t>);
static_assert(state_explorer::concepts::model<medium_model_t>);
static_assert(state_explorer::concepts::model<large_model_t>);

struct expected_counts_t
  {
  std::size_t states;
  std::size_t transitions;
  std::size_t depth;

  auto operator==(expected_counts_t const &) const -> bool = default;
  };

namespace
  {
  [[nodiscard]]
  constexpr auto counts_of(std::size_t active) noexcept -> expected_counts_t
    {
    std::size_t states{1};
    for(std::size_t left{active}; left != 0U; --left)
      states *= counters::values;
    return {
      .states = states,
      .transitions = active * counters::last_value * (states / counters::values),
      .depth = active * counters::last_value
    };
    }

  // Counted by hand.
  constexpr expected_counts_t one_counter{.states = 10, .transitions = 9, .depth = 9};
  constexpr expected_counts_t two_counters{.states = 100, .transitions = 180, .depth = 18};
  static_assert(counts_of(1) == one_counter);
  static_assert(counts_of(2) == two_counters);

  /// Prints the measurement, or the reason why there is none. Exceptions go to `main`.
  template<state_explorer::concepts::model model_t>
  [[nodiscard]]
  auto measure(std::size_t active) -> int
    {
    using clock_t = std::chrono::steady_clock;

    model_t const model{.active = active};
    auto const expected{counts_of(active)};

    auto const memory_before{peak_memory()};
    auto const start{clock_t::now()};
    // The limits are wider than the model, so the verdict must be `complete`.
    auto const report{
      state_explorer::explore(model, {.max_states = expected.states + 1U, .max_depth = expected.depth + 1U})
    };
    std::chrono::duration<double> const time{clock_t::now() - start};
    auto const memory_after{peak_memory()};

    if(not report)
      {
      std::println(stderr, "exploration failed: {}", report.error().message());
      return EXIT_FAILURE;
      }
    if(not memory_before or not memory_after)
      {
      std::println(stderr, "the memory of the process is not known");
      return EXIT_FAILURE;
      }
    expected_counts_t const found{.states = report->states, .transitions = report->transitions, .depth = report->depth};
    if(report->verdict != state_explorer::verdict_e::complete or found != expected)
      {
      std::println(
        stderr,
        "wrong result: {}, states {} of {}, transitions {} of {}, depth {} of {}",
        report->verdict,
        found.states,
        expected.states,
        found.transitions,
        expected.transitions,
        found.depth,
        expected.depth
      );
      return EXIT_FAILURE;
      }

    std::size_t const memory{*memory_after - *memory_before};
    std::println(
      "state_bytes={} states={} transitions={} seconds={:.4f} states_per_second={:.0f} memory_bytes={} "
      "bytes_per_state={:.0f}",
      sizeof(typename model_t::state_t),
      found.states,
      found.transitions,
      time.count(),
      double(found.states) / time.count(),
      memory,
      double(memory) / double(found.states)
    );
    return EXIT_SUCCESS;
    }

  [[nodiscard]]
  constexpr auto max_active(state_size_e size) noexcept -> std::size_t
    {
    switch(size)
      {
      case state_size_e::small:  return small_model_t::max_active;
      case state_size_e::large:  return large_model_t::max_active;
      case state_size_e::medium: return medium_model_t::max_active;
      }
    std::unreachable();
    }

  /// Exceptions go to `main`.
  [[nodiscard]]
  auto measure(state_size_e size, std::size_t active) -> int
    {
    switch(size)
      {
      case state_size_e::small:  return measure<small_model_t>(active);
      case state_size_e::large:  return measure<large_model_t>(active);
      case state_size_e::medium: return measure<medium_model_t>(active);
      }
    std::unreachable();
    }

  /// Exceptions go to `main`.
  [[nodiscard]]
  auto run(std::span<char const * const> arguments) -> int
    {
    if(arguments.size() == 3U)
      {
      auto const size{simple_enum::enum_cast<state_size_e>(std::string_view{arguments.subspan(1).front()})};
      std::string_view const text{arguments.back()};
      std::size_t active{};
      char const * const text_end{std::to_address(text.end())};
      auto const [end, error]{std::from_chars(std::to_address(text.begin()), text_end, active)};
      if(size and error == std::errc{} and end == text_end and active >= 1U and active <= max_active(*size))
        return measure(*size, active);
      }
    std::println(
      stderr,
      "usage: explore_benchmark small|medium|large N, N counters from 1 to {}, for medium to {}",
      small_model_t::max_active,
      medium_model_t::max_active
    );
    return EXIT_FAILURE;
    }
  }  // namespace
  }  // namespace benchmark

auto main(int argc, char const * const * argv) -> int
  {
  try
    {
    return benchmark::run(std::span{argv, std::size_t(argc)});
    }
  catch(std::exception const & error)
    {
    // std::bad_alloc or a failed write of std::println: there is no measurement.
    std::fputs(error.what(), stderr);
    return EXIT_FAILURE;
    }
  }
