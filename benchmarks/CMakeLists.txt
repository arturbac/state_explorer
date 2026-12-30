add_executable(explore_benchmark explore_benchmark.cc process_memory.cc)
target_link_libraries(explore_benchmark PRIVATE state_explorer::state_explorer state_explorer::warnings)

# Checks the counts of the smallest model only; the times are read from a run by hand in the release variant.
if(STATE_EXPLORER_ENABLE_TESTS)
  add_test(NAME explore_benchmark_small COMMAND explore_benchmark small 4)
  add_test(NAME explore_benchmark_medium COMMAND explore_benchmark medium 4)
  add_test(NAME explore_benchmark_large COMMAND explore_benchmark large 4)
endif()
