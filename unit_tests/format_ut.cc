// Only the public headers of the reports and errors: they give the formatter of their enums by themselves.
#include <state_explorer/comparison.h>
#include <state_explorer/errors.h>
#include <state_explorer/report.h>
#include <boost/ut.hpp>
#include <format>
#include <string>

using namespace boost::ut;
using state_explorer::compared_e;
using state_explorer::comparison_e;
using state_explorer::exploration_error_e;
using state_explorer::limit_e;
using state_explorer::rule_scope_e;
using state_explorer::unit_e;
using state_explorer::verdict_e;

static_assert(std::formattable<verdict_e, char>);
static_assert(std::formattable<limit_e, char>);
static_assert(std::formattable<rule_scope_e, char>);
static_assert(std::formattable<comparison_e, char>);
static_assert(std::formattable<compared_e, char>);
static_assert(std::formattable<unit_e, char>);
static_assert(std::formattable<exploration_error_e, char>);

namespace
  {
suite<"format"> const format_suite{
  [] -> void
  {
    "an enum of a report is its name"_test = [] -> void
    {
      std::string const text{std::format("{} {} {}", verdict_e::violation, limit_e::max_depth, rule_scope_e::step)};
      expect(text == "violation max_depth step") << text;
    };

    "an enum of a comparison is its name"_test = [] -> void
    {
      std::string const text{
        std::format("{} {} {}", comparison_e::match_bounded, compared_e::observation, unit_e::paths)
      };
      expect(text == "match_bounded observation paths") << text;
    };

    "an enum of an error is its name"_test = [] -> void
    {
      std::string const text{std::format("{}", exploration_error_e::out_of_memory)};
      expect(text == "out_of_memory") << text;
    };
  }
};
  }  // namespace

auto main() -> int {}
