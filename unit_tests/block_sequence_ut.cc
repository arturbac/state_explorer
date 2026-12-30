#include <state_explorer/detail/block_sequence.hpp>
#include <boost/ut.hpp>
#include <cstddef>
#include <format>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace block_sequence_ut
  {
/// Its copy throws when the value says so.
struct throwing_copy_t
  {
  int value;

  static constexpr int refused{-1};

  explicit throwing_copy_t(int initial) noexcept : value{initial} {}

  throwing_copy_t(throwing_copy_t const & other) : value{other.value}
    {
    if(value == refused)
      throw std::runtime_error{"copy"};
    }

  throwing_copy_t(throwing_copy_t &&) noexcept = default;
  auto operator=(throwing_copy_t const &) -> throwing_copy_t & = default;
  auto operator=(throwing_copy_t &&) noexcept -> throwing_copy_t & = default;
  ~throwing_copy_t() = default;
  };
  }  // namespace block_sequence_ut

using namespace boost::ut;
using block_sequence_ut::throwing_copy_t;
using state_explorer::detail::block_sequence_t;

namespace
  {
constexpr std::size_t block_size{4};
constexpr std::size_t three_blocks{(2U * block_size) + 1U};
/// The numbers of the elements of three blocks.
constexpr auto elements{std::views::iota(std::size_t{}, three_blocks)};

/// Longer than the buffer inside std::string, so every element has its own memory.
[[nodiscard]]
auto long_text(std::size_t number) -> std::string
  { return std::format("an element with its own memory, number {}", number); }

suite<"block_sequence"> const block_sequence_suite{
  [] -> void
  {
    "an empty sequence has no elements"_test = [] -> void
    {
      block_sequence_t<int, block_size> const sequence{};
      expect(sequence.size() == 0_ul) << "size" << sequence.size();
    };

    "the elements keep their order and address across the blocks"_test = [] -> void
    {
      block_sequence_t<std::size_t, block_size> sequence{};
      std::vector<std::size_t const *> addresses{};
      for(std::size_t const number: elements)
        {
        sequence.append(number);
        expect(sequence.size() == number + 1U) << "size" << sequence.size() << "after element" << number;
        addresses.emplace_back(&sequence.at(number));
        }
      for(std::size_t const number: elements)
        {
        expect(sequence.at(number) == number) << "element" << number << "is" << sequence.at(number);
        expect(&sequence.at(number) == addresses.at(number)) << "element" << number << "moved";
        }
    };

    "elements with their own memory"_test = [] -> void
    {
      block_sequence_t<std::string, block_size> sequence{};
      for(std::size_t const number: elements)
        sequence.append(long_text(number));
      for(std::size_t const number: elements)
        expect(sequence.at(number) == long_text(number)) << "element" << number << "is" << sequence.at(number);
    };

    "an exception of the copy adds nothing, also as the first element of a block"_test = [] -> void
    {
      block_sequence_t<throwing_copy_t, block_size> sequence{};
      throwing_copy_t const refused{throwing_copy_t::refused};
      for(std::size_t const number: elements)
        {
        expect(throws<std::runtime_error>([&sequence, &refused] -> void { sequence.append(refused); }))
          << "no exception before element" << number;
        expect(sequence.size() == number) << "size" << sequence.size() << "after the exception";
        sequence.append(throwing_copy_t{int(number)});
        }
      for(std::size_t const number: elements)
        expect(std::cmp_equal(sequence.at(number).value, number))
          << "element" << number << "is" << sequence.at(number).value;
    };
  }
};
  }  // namespace

auto main() -> int {}
