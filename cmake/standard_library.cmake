include(CheckCXXSourceCompiles)

# Also clang takes libstdc++ from the installed gcc; std::vector::append_range and others came with gcc 15.
check_cxx_source_compiles(
  "#include <version>
#if defined(_GLIBCXX_RELEASE) && _GLIBCXX_RELEASE < 15
#error the C++ library is too old
#endif
int main() {}"
  STATE_EXPLORER_STANDARD_LIBRARY_IS_NEW_ENOUGH)
if(NOT STATE_EXPLORER_STANDARD_LIBRARY_IS_NEW_ENOUGH)
  message(FATAL_ERROR "state_explorer needs libstdc++ of gcc 15 or newer.")
endif()
