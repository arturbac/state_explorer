#include "process_memory.h"
#include <fstream>
#include <string>
#include <system_error>

namespace benchmark
  {
auto peak_memory() -> state_explorer::expected_ec<std::size_t>
  {
  static constexpr std::size_t bytes_in_kilobyte{1024};

  // The file has lines like `VmHWM:     1234 kB`.
  std::ifstream status{"/proc/self/status"};
  for(std::string word; status >> word;)
    if(std::size_t kilobytes{}; word == "VmHWM:" and status >> kilobytes)
      return kilobytes * bytes_in_kilobyte;
  return cxx23::unexpected{std::make_error_code(std::errc::io_error)};
  }
  }  // namespace benchmark
