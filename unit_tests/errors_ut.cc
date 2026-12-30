#include <state_explorer/errors.h>
#include <boost/ut.hpp>
#include <system_error>

using namespace boost::ut;
using state_explorer::exploration_error_e;

namespace
  {
suite<"errors"> const errors_suite{
  [] -> void
  {
    "an error is never the value 0"_test = [] -> void
    {
      std::error_code const code{simple_enum::make_error_code(exploration_error_e::invalid_limits)};
      expect(static_cast<bool>(code)) << "expected an error, value" << code.value();
      expect(code.value() == 1_i) << "value" << code.value();
    };

    "the message names the error"_test = [] -> void
    {
      std::error_code const code{simple_enum::make_error_code(exploration_error_e::out_of_memory)};
      expect(code.message() == "Out Of Memory") << code.message();
      expect(code != simple_enum::make_error_code(exploration_error_e::no_initial_states)) << "errors compare equal";
      std::error_code const no_numbers{simple_enum::make_error_code(exploration_error_e::too_many_states)};
      expect(no_numbers.message() == "Too Many States") << no_numbers.message();
    };
  }
};
  }  // namespace

auto main() -> int {}
