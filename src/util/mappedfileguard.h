#pragma once

#include <cstddef>

namespace mixxx {

/// Bite DJ: keeps the program alive when a memory-mapped file goes away.
///
/// Touching a page of a mapped file that can't be read from the drive raises
/// SIGBUS, and that ends the whole program: both decks go silent because one
/// USB drive dropped off the bus. read() would only have returned an error.
///
/// While a guard exists, a failed access within its range gets zeros instead,
/// from the failed page to the end of the range, and failed() turns true. The
/// reader has to check failed() after using the data, and give up on this
/// mapping: it never recovers, the file has to be mapped anew.
///
/// The range must stay mapped for the lifetime of the guard. A SIGBUS
/// anywhere else is handled as if this didn't exist.
class MappedFileGuard {
  public:
    MappedFileGuard(const void* pData, std::size_t size);
    ~MappedFileGuard();
    MappedFileGuard(const MappedFileGuard&) = delete;
    MappedFileGuard& operator=(const MappedFileGuard&) = delete;

    bool failed() const;

  private:
    int m_slot;
};

} // namespace mixxx
