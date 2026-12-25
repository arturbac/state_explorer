#include <state_explorer/concepts.h>
#include <simple_enum/std_format.hpp>
#include <boost/ut.hpp>
#include <array>
#include <cstdint>
#include <utility>

namespace login_race
  {
struct state_t;
// Declared first only for -Wmissing-prototypes; the model below stays as in the design.
auto both_finished(state_t const & s) -> bool;
  }  // namespace login_race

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
BOOST_DESCRIBE_STRUCT(state_t, (), (login, revoke, session_open))

auto both_finished(state_t const & s) -> bool
  { return (s.login == login_e::finished or s.login == login_e::refused) and s.revoke == revoke_e::finished; }

struct model_t
  {
  using state_t = login_race::state_t;
  using event_t = event_e;
  using outcome_t = outcome_e;
  using step_t = state_explorer::step_t<state_t, outcome_t>;

  static auto initial_states() -> std::array<state_t, 1>
    { return {state_t{.login = login_e::before_check, .revoke = revoke_e::before_mark, .session_open = false}}; }

  static auto possible(state_t const & s, event_e event) -> bool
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

  static auto step(state_t s, event_e event) -> step_t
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

  static auto is_final(state_t const & s) -> bool { return both_finished(s); }

  static constexpr std::array state_rules{state_explorer::state_rule_t<state_t>{
    .name = "no open session after revocation",
    .applies = both_finished,
    .holds = [](state_t const & s) -> bool { return not s.session_open; }
  }};

  static constexpr state_explorer::no_step_rules_t step_rules{};
  };
  }  // namespace login_race

static_assert(state_explorer::concepts::model<login_race::model_t>);

using namespace boost::ut;
using login_race::event_e;
using login_race::model_t;
using login_race::outcome_e;

namespace
  {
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

    "a check after the mark is refused and ends the login"_test = [] -> void
    {
      auto const marked{model_t::step(model_t::initial_states().front(), event_e::u_mark_token).state};
      auto const refused{model_t::step(marked, event_e::s_check_token)};
      expect(refused.outcome == outcome_e::token_revoked) << "the check passed";
      expect(not model_t::possible(refused.state, event_e::o_open_session)) << "a session can still be opened";
    };
  }
};
  }  // namespace

auto main() -> int {}
