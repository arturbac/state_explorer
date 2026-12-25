#include <state_explorer/explore.hpp>
#include <state_explorer/to_text.hpp>
#include <boost/ut.hpp>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

// The model and the report of "A whole example" in README.md: a change here belongs there too.
namespace lost_update
  {
enum struct phase_e : uint8_t
  {
  before_read,
  before_write,
  finished
  };
enum struct event_e : uint8_t
  {
  a_reads,
  a_writes,
  b_reads,
  b_writes
  };
enum struct outcome_e : uint8_t
  {
  done
  };

consteval auto adl_enum_bounds(phase_e) { return simple_enum::adl_info{phase_e::before_read, phase_e::finished}; }

consteval auto adl_enum_bounds(event_e) { return simple_enum::adl_info{event_e::a_reads, event_e::b_writes}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::done}; }

struct client_t
  {
  int read;
  phase_e phase;

  auto operator==(client_t const &) const -> bool = default;
  };

struct state_t
  {
  client_t a;
  client_t b;
  int counter;

  auto operator==(state_t const &) const -> bool = default;
  };

struct model_t
  {
  using state_t = lost_update::state_t;
  using event_t = event_e;
  using outcome_t = outcome_e;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static auto initial_states() -> std::array<state_t, 1>
    {
    constexpr client_t client{.read = 0, .phase = phase_e::before_read};
    return {state_t{.a = client, .b = client, .counter = 0}};
    }

  static auto possible(state_t const & state, event_e event) -> bool
    {
    switch(event)
      {
      case event_e::a_reads:  return state.a.phase == phase_e::before_read;
      case event_e::a_writes: return state.a.phase == phase_e::before_write;
      case event_e::b_reads:  return state.b.phase == phase_e::before_read;
      case event_e::b_writes: return state.b.phase == phase_e::before_write;
      }
    std::unreachable();
    }

  static auto step(state_t state, event_e event) -> step_t
    {
    switch(event)
      {
      case event_e::a_reads: state.a = {.read = state.counter, .phase = phase_e::before_write}; break;
      case event_e::a_writes:
        state.a.phase = phase_e::finished;
        state.counter = state.a.read + 1;
        break;
      case event_e::b_reads: state.b = {.read = state.counter, .phase = phase_e::before_write}; break;
      case event_e::b_writes:
        state.b.phase = phase_e::finished;
        state.counter = state.b.read + 1;
        break;
      }
    return {.state = state, .outcome = outcome_e::done};
    }

  static auto is_final(state_t const & state) -> bool
    { return state.a.phase == phase_e::finished and state.b.phase == phase_e::finished; }

  static constexpr std::array state_rules{state_explorer::state_rule_t<state_t>{
    .name = "no update is lost",
    .applies = is_final,
    .holds = [](state_t const & state) -> bool { return state.counter == 2; }
  }};

  static constexpr state_explorer::no_step_rules_t step_rules{};
  };
  }  // namespace lost_update

using namespace boost::ut;

namespace
  {
suite<"readme"> const readme_suite{
  [] -> void
  {
    "the whole example"_test = [] -> void
    {
      constexpr std::string_view expected{
        "VIOLATION: no update is lost\n"
        "states 12, transitions 12, depth 4\n"
        "  0                    a={read=0 phase=before_read}  b={read=0 phase=before_read}  counter=0\n"
        "  1  a_reads  -> done  a={read=0 phase=before_write} b={read=0 phase=before_read}  counter=0\n"
        "  2  b_reads  -> done  a={read=0 phase=before_write} b={read=0 phase=before_write} counter=0\n"
        "  3  a_writes -> done  a={read=0 phase=finished}     b={read=0 phase=before_write} counter=1\n"
        "  4  b_writes -> done  a={read=0 phase=finished}     b={read=0 phase=finished}     counter=1\n"
        "rule \"no update is lost\": applied in 2 states\n"
      };
      auto const report{state_explorer::explore(lost_update::model_t{}, {.max_states = 1'000, .max_depth = 100})};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(state_explorer::to_text(*report) == expected) << state_explorer::to_text(*report);
    };
  }
};
  }  // namespace

auto main() -> int {}
