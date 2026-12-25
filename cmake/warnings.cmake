add_library(state_explorer_warnings INTERFACE)
add_library(state_explorer::warnings ALIAS state_explorer_warnings)

target_compile_options(
  state_explorer_warnings
  INTERFACE
    $<$<CXX_COMPILER_ID:Clang>:
    -Weverything
    -Wno-c++98-compat
    -Wno-c++98-compat-pedantic
    -Wno-pre-c++14-compat
    -Wno-pre-c++17-compat
    -Wno-pre-c++20-compat-pedantic
    -Wno-c++20-compat
    -Wno-ctad-maybe-unsupported
    -Wno-switch-default
    -Wno-padded
    -Wno-unsafe-buffer-usage
    -Wno-global-constructors
    -Wno-exit-time-destructors>
    $<$<CXX_COMPILER_ID:GNU>:
    -Wall
    -Wextra>)
