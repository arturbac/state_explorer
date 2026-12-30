# state_explorer

A small C++23 library that goes through all runs of a model, looks for broken rules and compares the model with the real
code step by step.

- `explore` visits every state of a model breadth-first and checks its rules. A violation comes with the shortest
  sequence of events that leads to it.
- `is_checked` does the same for a small model during the compilation, for `static_assert`.
- `compare_transitions` and `compare_paths` run the model and the code side by side and report the first difference.

Use it for a design with a few parts that act in any order: a login and a revocation, a lease with a deadline, the end of a
job. Out of scope: properties like "it ends some day", threads, states on disk.

## Build

Needed: clang 22, the C++ library of gcc 15 or newer, CMake 3.28, Ninja, Boost 1.89 from the system. simple_enum,
small_vectors, glaze and, for the tests, ut-ext come through CPM; `CPM_SOURCE_CACHE` names a cache of the downloads.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release -j"$(nproc)"
```

The preset `asan` builds with the address and undefined behaviour sanitizers. `cmake --workflow --preset release` runs all
three steps. The presets `kdevelop-release` and `kdevelop-debug` name no build directory: KDevelop gives its own.

In another project use `add_subdirectory` and link `state_explorer::state_explorer`; the tests and the benchmark are then
off, and so are the installation rules. They have the options `STATE_EXPLORER_ENABLE_TESTS`,
`STATE_EXPLORER_ENABLE_BENCHMARKS` and `STATE_EXPLORER_ENABLE_INSTALL`.

## Installation as a package

The package has the headers, a static library and a CMake package. It is built from a clone of the repository, in the
version of the clone; a new version is `git pull` in the clone and the script of the system again. The scripts take no
arguments and do not run git. The first build downloads the pinned dependencies; the Debian and Arch scripts check their sums. The tests run in
every build of the Debian and Arch packages, on Gentoo with `USE=test`.

| system | command | then |
|---|---|---|
| Gentoo | `packaging/gentoo/install-gentoo.sh` as root | `emerge` asks before the installation |
| Debian with libstdc++ 15 | `packaging/debian/build-debian.sh` | the printed `apt-get install` command as root |
| Arch Linux | `packaging/arch/build-arch.sh` as a regular account | the printed `pacman -U` command as root |

On Gentoo the script copies the ebuild `dev-cpp/state_explorer` into the overlay `/usr/local/portage/overlay`. The Debian
package is `libstate-explorer-dev`; the Debian and Arch scripts keep the packages in `~/.cache/state_explorer`. Way back:
the previous package from that directory (Gentoo: the binary copy, the script prints the command), or removal of the
package. `packaging/gentoo/test-ebuild.sh` tests the ebuild without an installation.

Without a package: `cmake --install build/release --prefix DIRECTORY --component state_explorer`.

A project uses the installed library like this:

```cmake
find_package(state_explorer 0.1 CONFIG REQUIRED)
target_link_libraries(my_tests PRIVATE state_explorer::state_explorer)
```

The headers of the library include simple_enum, small_vectors, glaze and Boost. `find_package(state_explorer)` uses the
targets `simple_enum::simple_enum` (or `simple_enum`), `small_vectors::small_vectors` (or `small_vectors`) and
`glaze::glaze` when the project already has them, for example from CPM before this call; only missing ones are looked for
in the system. small_vectors has a compiled part, so its target must be a library and not only a directory of headers.
Boost 1.89 or newer comes from the system.

## A whole example

Two clients read a counter and write it back, increased by one. Is an update ever lost?

```cpp
#include <state_explorer/explore.hpp>
#include <state_explorer/to_text.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <print>
#include <utility>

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

auto main() -> int
  {
  auto const report{state_explorer::explore(lost_update::model_t{}, {.max_states = 1'000, .max_depth = 100})};
  if(not report)
    {
    std::println(stderr, "not explored: {}", report.error().message());
    return EXIT_FAILURE;
    }
  std::print("{}", state_explorer::to_text(*report));
  return EXIT_SUCCESS;
  }
```

```text
VIOLATION: no update is lost
states 12, transitions 12, depth 4
  0                    a={read=0 phase=before_read}  b={read=0 phase=before_read}  counter=0
  1  a_reads  -> done  a={read=0 phase=before_write} b={read=0 phase=before_read}  counter=0
  2  b_reads  -> done  a={read=0 phase=before_write} b={read=0 phase=before_write} counter=0
  3  a_writes -> done  a={read=0 phase=finished}     b={read=0 phase=before_write} counter=1
  4  b_writes -> done  a={read=0 phase=finished}     b={read=0 phase=finished}     counter=1
rule "no update is lost": applied in 2 states
```

The enums of the reports and of the errors, for example `report->verdict`, have a `std::formatter` that gives the name of
the value: `std::println("{}", report->verdict)`. A logger built on `std::format` prints them the same way, for example
spdlog with `SPDLOG_USE_STD_FORMAT`.

## How to describe a model

A model is a type that satisfies `state_explorer::concepts::model`. `static_assert` with this concept, or with the ones it
is made of, shows what is missing.

| member | meaning |
|---|---|
| `state_t` | the whole state as a value: a plain structure with a default `operator==` |
| `event_t` | an enum, or a structure with parameters and a function `kind()` that returns an enum |
| `outcome_t` | what the caller of the operation gets: a value, also for a refusal; not a part of the state |
| `initial_states()` | a range with at least one state |
| `possible(state, event)` | for an enum: can this event happen in this state |
| `events(state)` | instead of `possible`: the events of this state in a fixed order, for example with parameters |
| `step(state, event)` | the new state and the outcome, without side effects |
| `is_final(state)` | is it right that nothing more happens in this state |
| `state_rules` | rules for every state: `name`, `applies`, `holds` |
| `step_rules` | rules for every step (before, event, outcome, after), or `no_step_rules_t` |

- Every enum needs `adl_enum_bounds` of simple_enum with its first and its last value. The tool does not see a value outside
  these bounds: such an event is never tried and the report does not name it. Correct the bounds with every new value.
- The enum of the events has no gaps between its values, and its last value is not the largest one of the underlying type,
  so the type is not `bool`; another enum does not compile. Give it an underlying type, for example
  `enum struct event_e : uint8_t`, and do not put it in an anonymous namespace.
- A model has `possible` or `events`, not both: a member with the name of the other one, also a private one or one with other
  arguments, does not compile. In a `final` model the tool finds only a function that it can call.
- The tool reads the members of a structure by reflection: a new member enters the hash and the report by itself. The type
  must be an aggregate without base classes and must not be in an anonymous namespace.
- An own `hash_value` or `std::formatter` of a type comes before the reflection.
- `applies` can be left out; the rule then applies always. `holds` is required.

Three habits make a model useful:

- A call that the code must refuse is an ordinary event with a refusal as its outcome. Leave out only what a caller cannot
  do; otherwise the refusals never reach the code.
- Two activities at the same time are separate steps. The tool tries every order of them.
- Time and identifiers are relative or come from a small set, for example "before the deadline" and "after the deadline".
  A growing counter gives an endless number of states.

Longer models: `unit_tests/login_race_ut.cc` (a login and a revocation of its token) and `unit_tests/compare_ut.cc` (a lease with
an owner, a deadline and effects).

## How to read the result of `explore`

| first line | meaning |
|---|---|
| `COMPLETE` | every state was visited and no rule was broken |
| `BOUNDED: limit value` | no rule was broken, but a limit kept some states out |
| `VIOLATION: rule` | the shortest sequence to a state or a step that breaks the rule |
| `DEADLOCK` | the shortest sequence to a state that has no event and is not final |

- The second line has the number of states, the number of transitions and the depth: the longest of the shortest ways to a
  state. The search ends at the first violation or deadlock, so the numbers then cover only the part explored so far.
- Line 0 of the sequence is the initial state. Every other line has the event, its outcome and the state after it.
- `event kinds not seen` lists events that never happened. The model may be wrong there.
- `WARNING: rule` means that the rule never applied, so it checked nothing.
- An error is not a report and never means "checked": `invalid_limits`, `no_initial_states`, `out_of_memory`,
  `invalid_rule` (a rule without `holds`) and `too_many_states` (the model has more than 2^32 states and the limits allow
  them). Exceptions of the model go to the caller.
- An internal error of the library, a defect that no model and no limit should cause, writes a message to stderr and ends the
  program with `std::abort`: going on could give a false `COMPLETE`.

The caller always gives the limits. `max_states` equal to the number of states, or `max_depth` equal to the depth, still gives
`COMPLETE`.

## How to check a small model during the compilation

A broken rule can stop the build, also a build without tests. It pays off most when `step` of the model calls the same
`constexpr` function that the real code uses.

```cpp
#include <state_explorer/static_check.hpp>

constexpr state_explorer::limits_t limits{.max_states = 100, .max_depth = 20};
static_assert(state_explorer::is_checked(model_t{}, limits), state_explorer::why_not_checked(model_t{}, limits));
```

```text
error: static assertion failed ...: violation: no open session after revocation; events: s_check_token -> u_mark_token ->
z_close_session -> o_open_session
```

- The model is the same as for `explore`, but its functions and the predicates of its rules must be `constexpr`.
- `is_checked` is true only when every state was visited, no rule is broken, there is no deadlock and every rule applied at
  least once. The compiler has no place for a warning, so a rule that checked nothing and a reached limit give false.
- `why_not_checked` gives the reason, and nothing for a checked model. It does not list the event kinds that never happened;
  `explore` does.
- Use it for up to about 100 states. The compiler has a limit of steps; many events in a state and a large state bring it
  closer. clang then says `constexpr evaluation hit maximum step limit`: explore such a model in a test.
- Put the check in a `.cc` file, not in a header: every file that includes the header pays for its compilation.
- A computed message of `static_assert` belongs to C++26; clang warns with `-Wc++26-extensions`. Without the second argument
  the check is the same, only without the reason.

## How to compare a model with code

The functions are in `<state_explorer/compare.hpp>`. The model adds `observation_t` and `observe(state)`: the part of the
state that the code can show. A function makes the subject, the code under test, for an initial state:

```cpp
struct subject_t
  {
  auto apply(event_t const & event) -> outcome_t;     // calls the real code
  auto observe() const -> observation_t;              // reads its state
  };

auto const make_subject{[](state_t const & initial) -> subject_t { return subject_t{initial}; }};

compare_transitions(model, make_subject, {.max_states = 1'000, .max_depth = 100});
compare_paths(model, make_subject, {.max_length = 6, .max_paths = 1'000'000});
```

- The initial observation is compared first, then the outcome and the observation after every step. Every sequence gets a
  new subject. The subject turns the events of the model into real times and identifiers.
- `compare_transitions` takes every transition of the model once, by the shortest way to its state. It does not see a defect
  that depends on the way.
- `compare_paths` takes every sequence of events up to `max_length`. It sees such a defect, but the number of sequences grows
  very fast, so keep `max_length` small.
- `MATCH` of `compare_paths` covers the sequences up to `max_length`; it does not say whether the model has longer ones.
- `MATCH` and `MATCH BOUNDED` give the number of transitions or paths without a difference. `DIFFERENCE` gives the value of
  the model, the value of the code and the sequence, which has the smallest length for the chosen function.
- The comparison does not check the rules of the model; `explore` does.

## What the tool does not check

- The division of an activity into indivisible steps is an assumption of the model. The tool calls single operations in its
  own order and does not check the order in the code that calls them. Write such assumptions in the model, with a reference
  to the place in the code.
- A match covers only the compared sequences and only what is in the outcome and the observation.
- A difference does not say who is right: the defect can be in the code or in the model.

## Places with state

None: the library computes in one thread and keeps nothing between two calls, in the memory or on disk.

## Benchmark

`explore_benchmark small|medium|large N` explores N independent counters with 10 values each, 10^N states of 28 bytes,
61 bytes or 1 kB. N is at most 6, for `medium` at most 7. It checks the counts, which are known in advance, and prints the
time and the growth of the peak memory. Read the times from the release variant.
