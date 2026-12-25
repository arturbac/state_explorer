#include <state_explorer/reflect.hpp>
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The types are outside of an anonymous namespace: the reflection of glaze needs external names.
namespace reflect_ut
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

consteval auto adl_enum_bounds(login_e) { return simple_enum::adl_info{login_e::before_check, login_e::refused}; }

consteval auto adl_enum_bounds(revoke_e) { return simple_enum::adl_info{revoke_e::before_mark, revoke_e::finished}; }

struct state_t
  {
  login_e login;
  revoke_e revoke;
  bool session_open;
  };

struct single_t
  {
  int value;
  };

struct array_t
  {
  std::array<int, 3> slots;
  std::array<single_t, 2> entries;
  std::array<revoke_e, 1> phases;
  };

struct nested_t
  {
  uint32_t owner;
  state_t inner;
  };

inline constexpr std::size_t own_hash{17};

struct own_hash_t
  {
  int value;

  friend auto hash_value(own_hash_t const &) -> std::size_t { return own_hash; }
  };

struct holds_own_hash_t
  {
  own_hash_t member;
  };

struct own_text_t
  {
  int value;
  };

struct holds_own_text_t
  {
  own_text_t member;
  };

struct limits_t
  {
  std::string name;
  std::vector<int> numbers;
  std::optional<single_t> deadline;
  };

struct unordered_t
  {
  std::unordered_set<std::string> names;
  std::unordered_map<int, int> amounts;

  auto operator==(unordered_t const &) const -> bool = default;
  };

struct item_t
  {
  int value;

  auto operator==(item_t const &) const -> bool = default;
  };

struct maps_t
  {
  std::unordered_map<int, item_t> unordered;
  std::map<int, item_t> ordered;

  auto operator==(maps_t const &) const -> bool = default;
  };

struct empty_t
  {
  };

struct any_visitor_t
  {
  void operator()(std::string_view, auto const &) const;
  };

struct int_visitor_t
  {
  void operator()(std::string_view, int const &) const;
  };
  }  // namespace reflect_ut

template<>
struct std::formatter<reflect_ut::own_text_t> : std::formatter<std::string_view>
  {
  auto format(reflect_ut::own_text_t const &, std::format_context & context) const -> std::format_context::iterator
    { return std::formatter<std::string_view>::format("own text", context); }
  };

static_assert(state_explorer::concepts::printable<reflect_ut::own_text_t>);
static_assert(state_explorer::concepts::member_visitor<reflect_ut::any_visitor_t, reflect_ut::state_t>);
static_assert(state_explorer::concepts::member_visitor<reflect_ut::int_visitor_t, reflect_ut::single_t>);
static_assert(not state_explorer::concepts::member_visitor<reflect_ut::int_visitor_t, reflect_ut::nested_t>);
static_assert(not state_explorer::concepts::member_visitor<reflect_ut::any_visitor_t, int>);

using namespace boost::ut;
using namespace reflect_ut;
using state_explorer::hash_of;

namespace
  {
[[nodiscard]]
auto text_of(state_explorer::concepts::reportable auto const & value) -> std::string
  {
  state_explorer::text_buffer_t buffer{};
  state_explorer::append_text(buffer, value);
  return buffer.text;
  }

suite<"reflect"> const reflect_suite{
  [] -> void
  {
    "text of the state of P1"_test = [] -> void
    {
      auto const text{text_of(state_t{.login = login_e::checked, .revoke = revoke_e::marked, .session_open = true})};
      expect(text == "login=checked revoke=marked session_open=true") << text;
    };

    "every state of P1 has its own hash"_test = [] -> void
    {
      std::set<std::size_t> hashes;
      for(auto const login: {login_e::before_check, login_e::checked, login_e::finished, login_e::refused})
        for(auto const revoke: {revoke_e::before_mark, revoke_e::marked, revoke_e::finished})
          for(bool const open: {false, true})
            hashes.insert(hash_of(state_t{.login = login, .revoke = revoke, .session_open = open}));
      expect(hashes.size() == 24_ul) << "different hashes:" << hashes.size();
    };

    "a single member"_test = [] -> void
    {
      expect(text_of(single_t{.value = 1}) == "value=1") << text_of(single_t{.value = 1});
      expect(hash_of(single_t{.value = 1}) != hash_of(single_t{.value = 2})) << "the member is not hashed";
    };

    "arrays of numbers, structures and enums"_test = [] -> void
    {
      array_t const value{.slots = {1, 2, 3}, .entries = {{{.value = 4}, {.value = 5}}}, .phases = {revoke_e::marked}};
      array_t const swapped{
        .slots = {1, 2, 3}, .entries = {{{.value = 5}, {.value = 4}}}, .phases = {revoke_e::marked}
      };
      expect(text_of(value) == "slots=[1, 2, 3] entries=[value=4, value=5] phases=[marked]") << text_of(value);
      expect(hash_of(value) != hash_of(swapped)) << "the order of the elements is lost";
    };

    "a nested structure"_test = [] -> void
    {
      nested_t const value{
        .owner = 9, .inner = {.login = login_e::refused, .revoke = revoke_e::finished, .session_open = false}
      };
      nested_t other{value};
      other.inner.session_open = true;
      expect(text_of(value) == "owner=9 inner={login=refused revoke=finished session_open=false}") << text_of(value);
      expect(hash_of(value) != hash_of(other)) << "the nested member is not hashed";
    };

    "texts, empty ranges and optional values"_test = [] -> void
    {
      limits_t const empty{.name = {}, .numbers = {}, .deadline = std::nullopt};
      limits_t const full{.name = "a b", .numbers = {1}, .deadline = single_t{.value = 0}};
      limits_t const without_deadline{.name = "a b", .numbers = {1}, .deadline = std::nullopt};
      expect(text_of(empty) == "name= numbers=[] deadline=none") << text_of(empty);
      expect(text_of(full) == "name=a b numbers=[1] deadline=value=0") << text_of(full);
      expect(hash_of(full) != hash_of(without_deadline)) << "an empty optional equals the value 0";
    };

    "equal unordered containers filled in another order"_test = [] -> void
    {
      unordered_t first{};
      unordered_t second{};
      constexpr std::array numbers{1, 2, 3, 4, 5};
      for(int const number: numbers)
        {
        first.names.emplace(std::format("name {}", number));
        first.amounts.emplace(number, number);
        }
      for(int const number: numbers | std::views::reverse)
        {
        second.names.emplace(std::format("name {}", number));
        second.amounts.emplace(number, number);
        }
      expect(fatal(first == second)) << "the containers differ";
      expect(not std::ranges::equal(first.names, second.names)) << "the same order, the test checks nothing";
      expect(hash_of(first) == hash_of(second)) << "equal values have different hashes";
      second.amounts.at(1) = 2;
      expect(hash_of(first) != hash_of(second)) << "an element is not hashed";
    };

    "maps with structures"_test = [] -> void
    {
      maps_t const first{.unordered = {{1, {.value = 1}}, {2, {.value = 2}}}, .ordered = {{1, {.value = 1}}}};
      maps_t const second{.unordered = {{2, {.value = 2}}, {1, {.value = 1}}}, .ordered = {{1, {.value = 1}}}};
      expect(fatal(first == second)) << "the maps differ";
      expect(hash_of(first) == hash_of(second)) << "equal values have different hashes";
      maps_t other_unordered{first};
      other_unordered.unordered.at(1).value = 3;
      expect(hash_of(first) != hash_of(other_unordered)) << "a structure in the unordered map is not hashed";
      maps_t other_ordered{first};
      other_ordered.ordered.at(1).value = 3;
      expect(hash_of(first) != hash_of(other_ordered)) << "a structure in the ordered map is not hashed";
      expect(hash_of(std::map<int, item_t>{{1, {.value = 2}}}) != hash_of(std::map<int, item_t>{{2, {.value = 2}}}))
        << "the key is not hashed";
    };

    "text of maps"_test = [] -> void
    {
      maps_t const value{.unordered = {{1, {.value = 2}}}, .ordered = {{1, {.value = 2}}, {3, {.value = 4}}}};
      expect(text_of(value) == "unordered=[(1, {value=2})] ordered=[(1, {value=2}), (3, {value=4})]") << text_of(value);
      std::map<int, int> const numbers{{1, 2}};
      expect(text_of(numbers) == "[(1, 2)]") << text_of(numbers);
      std::map<int, own_text_t> const own_texts{{1, {.value = 2}}};
      expect(text_of(own_texts) == "[(1, own text)]") << text_of(own_texts);
      std::map<int, std::optional<item_t>> const optional_items{{1, std::nullopt}};
      expect(text_of(optional_items) == "[(1, none)]") << text_of(optional_items);
    };

    "a structure without members"_test = [] -> void
    {
      expect(text_of(empty_t{}).empty()) << text_of(empty_t{});
      expect(hash_of(empty_t{}) == hash_of(empty_t{})) << "equal values have different hashes";
    };

    "an own hash_value comes before the members"_test = [] -> void
    {
      expect(hash_of(own_hash_t{.value = 1}) == own_hash) << hash_of(own_hash_t{.value = 1});
      expect(hash_of(holds_own_hash_t{.member = {.value = 1}}) == hash_of(holds_own_hash_t{.member = {.value = 2}}))
        << "the own hash of a member is not used";
    };

    "an own formatter comes before the members"_test = [] -> void
    {
      expect(text_of(own_text_t{.value = 1}) == "own text") << text_of(own_text_t{.value = 1});
      auto const text{text_of(holds_own_text_t{.member = {.value = 1}})};
      expect(text == "member=own text") << text;
    };
  }
};
  }  // namespace

auto main() -> int {}
