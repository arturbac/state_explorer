#pragma once

#include <small_vectors/small_vector.h>
#include <small_vectors/static_vector.h>
#include <concepts>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace state_explorer::detail
  {
/// Elements in the order of their addition, kept in blocks of `block_size` elements. An added element never moves: its
/// address stays valid as long as the sequence. Growing does not copy the elements.
template<std::copyable type, std::size_t block_size>
class block_sequence_t
  {
  static_assert(block_size != 0U, "a block has a place for an element");

  using block_t = small_vectors::static_vector<type, block_size>;

  small_vectors::vector<std::unique_ptr<block_t>> blocks_;
  std::size_t size_{};

public:
  static constexpr std::size_t elements_of_block{block_size};

  block_sequence_t() = default;
  block_sequence_t(block_sequence_t const &) = delete;
  block_sequence_t(block_sequence_t &&) = delete;
  auto operator=(block_sequence_t const &) -> block_sequence_t & = delete;
  auto operator=(block_sequence_t &&) -> block_sequence_t & = delete;
  ~block_sequence_t() = default;

  [[nodiscard]]
  auto size() const noexcept -> std::size_t
    { return size_; }

  /// The index must be smaller than `size()`; small_vectors ends the program otherwise.
  [[nodiscard]]
  auto at(std::size_t index) const noexcept [[clang::lifetimebound]] -> type const &
    { return small_vectors::at(*blocks_.at(index / block_size), index % block_size); }

  /// std::bad_alloc and an exception of the copy go to the caller; the sequence then has the same elements as before.
  /// `explore` and `compare_transitions` catch std::bad_alloc and leave an exception of the copy to their caller.
  void append(type const & value)
    {
    if(size_ == blocks_.size() * block_size)
      add_block();
    // The result is checked: static_vector leaves out an element without a place and goes on. A lost state would give a
    // false `complete`. The last block always has a place here, so this is a defect of this class and ends the program.
    if(blocks_.back()->emplace_back(value) != small_vectors::vector_outcome_e::no_error) [[unlikely]]
      {
      std::fputs("state_explorer: internal error, the last block has no place for an element\n", stderr);
      std::abort();
      }
    ++size_;
    }

private:
  /// The only place where a block is made. `for_overwrite`: the memory of the elements is not filled with zeros, so the
  /// system gives only the pages that are used. std::bad_alloc goes to the caller of `append`.
  void add_block() { blocks_.emplace_back(std::make_unique_for_overwrite<block_t>()); }
  };
  }  // namespace state_explorer::detail
