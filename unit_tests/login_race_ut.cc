#include "static_check_test.hpp"
#include <state_explorer/explore.hpp>
#include <state_explorer/to_text.hpp>
#include <simple_enum/std_format.hpp>
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

// P1: a login and a revocation of the same token, step by step, in every order.
namespace login_race
  {
enum struct login_e : uint8_t
  {
  before_check,
  checked,
  finished,
  refused
  };
enum struct revoke_e : uint8_t
  {
  before_mark,
  marked,
  finished
  };
enum struct event_e : uint8_t
  {
  s_check_token,
  o_open_session,
  u_mark_token,
  z_close_session
  };
enum struct outcome_e : uint8_t
  {
  done,
  token_revoked
  };

consteval auto adl_enum_bounds(login_e) { return simple_enum::adl_info{login_e::before_check, login_e::refused}; }

consteval auto adl_enum_bounds(revoke_e) { return simple_enum::adl_info{revoke_e::before_mark, revoke_e::finished}; }

consteval auto adl_enum_bounds(event_e)
  { return simple_enum::adl_info{event_e::s_check_token, event_e::z_close_session}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::token_revoked}; }

struct state_t
  {
  login_e login;
  revoke_e revoke;
  bool session_open;

  auto operator==(state_t const &) const -> bool = default;
  };

constexpr auto both_finished(state_t const & s) -> bool
  { return (s.login == login_e::finished or s.login == login_e::refused) and s.revoke == revoke_e::finished; }

struct model_t
  {
  using state_t = login_race::state_t;
  using event_t = event_e;
  using outcome_t = outcome_e;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static constexpr auto initial_states() -> std::array<state_t, 1>
    { return {state_t{.login = login_e::before_check, .revoke = revoke_e::before_mark, .session_open = false}}; }

  static constexpr auto possible(state_t s, event_e event) -> bool
    {
    switch(event)
      {
      case event_e::s_check_token:   return s.login == login_e::before_check;
      case event_e::o_open_session:  return s.login == login_e::checked;
      case event_e::u_mark_token:    return s.revoke == revoke_e::before_mark;
      case event_e::z_close_session: return s.revoke == revoke_e::marked;
      }
    std::unreachable();
    }

  static constexpr auto step(state_t s, event_e event) -> step_t
    {
    switch(event)
      {
      case event_e::s_check_token:
        if(s.revoke != revoke_e::before_mark)
          {
          s.login = login_e::refused;
          return {.state = s, .outcome = outcome_e::token_revoked};
          }
        s.login = login_e::checked;
        return {.state = s, .outcome = outcome_e::done};
      case event_e::o_open_session:
        s.login = login_e::finished;
        s.session_open = true;
        return {.state = s, .outcome = outcome_e::done};
      case event_e::u_mark_token: s.revoke = revoke_e::marked; return {.state = s, .outcome = outcome_e::done};
      case event_e::z_close_session:
        s.revoke = revoke_e::finished;
        s.session_open = false;
        return {.state = s, .outcome = outcome_e::done};
      }
    std::unreachable();
    }

  static constexpr auto is_final(state_t s) -> bool { return both_finished(s); }

  static constexpr std::array state_rules{state_explorer::state_rule_t<state_t>{
    .name = "no open session after revocation",
    .applies = both_finished,
    .holds = [](state_t const & s) -> bool { return not s.session_open; }
  }};

  static constexpr state_explorer::no_step_rules_t step_rules{};
  };
  }  // namespace login_race

// P2: the same with a second check of the token after the session is opened.
namespace login_race_recheck
  {
enum struct login_e : uint8_t
  {
  before_check,
  checked,
  opened,
  finished,
  refused
  };
enum struct revoke_e : uint8_t
  {
  before_mark,
  marked,
  finished
  };
enum struct event_e : uint8_t
  {
  s_check_token,
  o_open_session,
  k_recheck_token,
  u_mark_token,
  z_close_session
  };
enum struct outcome_e : uint8_t
  {
  done,
  token_revoked
  };

consteval auto adl_enum_bounds(login_e) { return simple_enum::adl_info{login_e::before_check, login_e::refused}; }

consteval auto adl_enum_bounds(revoke_e) { return simple_enum::adl_info{revoke_e::before_mark, revoke_e::finished}; }

consteval auto adl_enum_bounds(event_e)
  { return simple_enum::adl_info{event_e::s_check_token, event_e::z_close_session}; }

consteval auto adl_enum_bounds(outcome_e) { return simple_enum::adl_info{outcome_e::done, outcome_e::token_revoked}; }

struct state_t
  {
  login_e login;
  revoke_e revoke;
  bool session_open;

  auto operator==(state_t const &) const -> bool = default;
  };

constexpr auto both_finished(state_t const & s) -> bool
  { return (s.login == login_e::finished or s.login == login_e::refused) and s.revoke == revoke_e::finished; }

struct model_t
  {
  using state_t = login_race_recheck::state_t;
  using event_t = event_e;
  using outcome_t = outcome_e;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static constexpr auto initial_states() -> std::array<state_t, 1>
    { return {state_t{.login = login_e::before_check, .revoke = revoke_e::before_mark, .session_open = false}}; }

  static constexpr auto possible(state_t s, event_e event) -> bool
    {
    switch(event)
      {
      case event_e::s_check_token:   return s.login == login_e::before_check;
      case event_e::o_open_session:  return s.login == login_e::checked;
      case event_e::k_recheck_token: return s.login == login_e::opened;
      case event_e::u_mark_token:    return s.revoke == revoke_e::before_mark;
      case event_e::z_close_session: return s.revoke == revoke_e::marked;
      }
    std::unreachable();
    }

  static constexpr auto step(state_t s, event_e event) -> step_t
    {
    switch(event)
      {
      case event_e::s_check_token:
        if(s.revoke != revoke_e::before_mark)
          {
          s.login = login_e::refused;
          return {.state = s, .outcome = outcome_e::token_revoked};
          }
        s.login = login_e::checked;
        return {.state = s, .outcome = outcome_e::done};
      case event_e::o_open_session:
        s.login = login_e::opened;
        s.session_open = true;
        return {.state = s, .outcome = outcome_e::done};
      case event_e::k_recheck_token:
        s.login = login_e::finished;
        s.session_open = s.revoke == revoke_e::before_mark;
        return {.state = s, .outcome = outcome_e::done};
      case event_e::u_mark_token: s.revoke = revoke_e::marked; return {.state = s, .outcome = outcome_e::done};
      case event_e::z_close_session:
        s.revoke = revoke_e::finished;
        s.session_open = false;
        return {.state = s, .outcome = outcome_e::done};
      }
    std::unreachable();
    }

  static constexpr auto is_final(state_t s) -> bool { return both_finished(s); }

  static constexpr std::array state_rules{state_explorer::state_rule_t<state_t>{
    .name = "no open session after revocation",
    .applies = both_finished,
    .holds = [](state_t const & s) -> bool { return not s.session_open; }
  }};

  static constexpr state_explorer::no_step_rules_t step_rules{};
  };
  }  // namespace login_race_recheck

/// P1 with the rule switched off.
struct without_rule_t : login_race::model_t
  {
  static constexpr std::array<state_explorer::state_rule_t<login_race::state_t>, 0> state_rules{};
  };

static_assert(state_explorer::concepts::model<login_race::model_t>);
static_assert(state_explorer::concepts::model<login_race_recheck::model_t>);

using namespace boost::ut;
using login_race::event_e;
using login_race::model_t;
using login_race::outcome_e;

namespace
  {
constexpr state_explorer::limits_t wide{.max_states = 1'000, .max_depth = 100};

/// A model without data, for the tests of `is_checked`.
template<state_explorer::concepts::model model_type>
[[nodiscard]]
constexpr auto make() -> model_type
  { return {}; }

static_assert(
  static_check_test::is_text<make<model_t>, wide>("violation: no open session after revocation; events: "
                                                  "s_check_token -> u_mark_token -> z_close_session -> o_open_session")
);
static_assert(state_explorer::is_checked(login_race_recheck::model_t{}, wide));

// The limits equal to the model and smaller by one.
constexpr state_explorer::limits_t exact{.max_states = 12, .max_depth = 4};
constexpr state_explorer::limits_t state_missing{.max_states = 11, .max_depth = 4};
constexpr state_explorer::limits_t depth_missing{.max_states = 12, .max_depth = 3};
static_assert(state_explorer::is_checked(without_rule_t{}, exact));
static_assert(not state_explorer::is_checked(without_rule_t{}, state_missing));
static_assert(not state_explorer::is_checked(without_rule_t{}, depth_missing));

suite<"login race"> const login_race_suite{
  [] -> void
  {
    "the known sequence S, U, Z, O leaves a session open"_test = [] -> void
    {
      auto state{model_t::initial_states().front()};
      for(event_e const event:
          {event_e::s_check_token, event_e::u_mark_token, event_e::z_close_session, event_e::o_open_session})
        {
        expect(model_t::possible(state, event)) << "not possible:" << simple_enum::enum_name(event);
        expect(not model_t::is_final(state)) << "final before:" << simple_enum::enum_name(event);
        auto const [next, outcome]{model_t::step(state, event)};
        expect(outcome == outcome_e::done) << "refused:" << simple_enum::enum_name(event);
        state = next;
        }
      auto const & rule{model_t::state_rules.front()};
      expect(model_t::is_final(state)) << "the last state is not final";
      expect(rule.applies(state)) << "the rule does not apply in the last state";
      expect(not rule.holds(state)) << "the rule holds, but the session is open";
    };

    "P1: the only sequence that leaves a session open"_test = [] -> void
    {
      auto const report{state_explorer::explore(model_t{}, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == state_explorer::verdict_e::violation) << state_explorer::to_text(*report);
      expect(fatal(report->trace.has_value())) << "no trace";
      std::vector<event_e> events;
      std::ranges::transform(
        report->trace->steps,
        std::back_inserter(events),
        [](state_explorer::trace_t<model_t>::step_t const & step) -> event_e { return step.event; }
      );
      std::vector const expected{
        event_e::s_check_token, event_e::u_mark_token, event_e::z_close_session, event_e::o_open_session
      };
      expect(events == expected) << state_explorer::to_text(*report);
    };

    "P1: the text of the report"_test = [] -> void
    {
      constexpr std::string_view expected{
        "VIOLATION: no open session after revocation\n"
        "states 12, transitions 13, depth 4\n"
        "  0                           login=before_check revoke=before_mark session_open=false\n"
        "  1  s_check_token   -> done  login=checked      revoke=before_mark session_open=false\n"
        "  2  u_mark_token    -> done  login=checked      revoke=marked      session_open=false\n"
        "  3  z_close_session -> done  login=checked      revoke=finished    session_open=false\n"
        "  4  o_open_session  -> done  login=finished     revoke=finished    session_open=true\n"
        "rule \"no open session after revocation\": applied in 3 states\n"
      };
      auto const report{state_explorer::explore(model_t{}, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(state_explorer::to_text(*report) == expected) << state_explorer::to_text(*report);
    };

    "P1 without the rule: 12 states and 13 transitions"_test = [] -> void
    {
      auto const report{state_explorer::explore(without_rule_t{}, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == state_explorer::verdict_e::complete) << state_explorer::to_text(*report);
      expect(report->states == 12_ul and report->transitions == 13_ul) << state_explorer::to_text(*report);
    };

    "P2: the second check removes the violation"_test = [] -> void
    {
      auto const report{state_explorer::explore(login_race_recheck::model_t{}, wide)};
      expect(fatal(report.has_value())) << "an error instead of a report";
      expect(report->verdict == state_explorer::verdict_e::complete) << state_explorer::to_text(*report);
      expect(fatal(report->rule_uses.size() == 1_ul)) << "unexpected number of rule uses";
      expect(report->rule_uses.front().uses > 0_ul) << state_explorer::to_text(*report);
      expect(report->kinds_not_seen.empty()) << state_explorer::to_text(*report);
    };

    "a check after the mark is refused and ends the login"_test = [] -> void
    {
      auto const marked{model_t::step(model_t::initial_states().front(), event_e::u_mark_token).state};
      auto const refused{model_t::step(marked, event_e::s_check_token)};
      expect(refused.outcome == outcome_e::token_revoked) << "the check passed";
      expect(not model_t::possible(refused.state, event_e::o_open_session)) << "a session can still be opened";
    };

    "P1 and P2: the compiler finds the same as explore"_test = [] -> void
    {
      static_check_test::expect_same_for_all<make<model_t>, make<without_rule_t>, make<login_race_recheck::model_t>>();
    };
  }
};
  }  // namespace

auto main() -> int {}
