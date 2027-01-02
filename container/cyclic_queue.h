//---------------------------------------------------------------------------

#pragma once
#include <assert.h>
#include <stddef.h>
#include <type_traits>

//---------------------------------------------------------------------------

// CyclicQueue only supports consumers in main thread.
// Producers can be in main thread or ISRs.
template <typename T, size_t N, bool VOLATILE_INDICES = false>
class CyclicQueue {
private:
  static_assert(N > 0 && (N & (N - 1)) == 0, "N must be a power of 2");

  template <typename IT> struct Iterator {
    size_t i;
    IT *data;

    bool operator!=(size_t endIndex) const { return i != endIndex; }
    void operator++() { ++i; }
    IT &operator*() const { return data[i & (N - 1)]; }
  };

public:
  void Reset() {
    startIndex = 0;
    endIndex = 0;
  }

  bool IsEmpty() const { return startIndex == endIndex; }
  bool IsNotEmpty() const { return startIndex != endIndex; }
  bool IsFull() const { return endIndex - startIndex == N; }
  bool IsNotFull() const { return endIndex - startIndex != N; }
  size_t GetCount() const { return endIndex - startIndex; }
  size_t GetCapacity() const { return N; }
  size_t GetAvailable() const { return N - GetCount(); }

  T &Add() {
    const size_t index = endIndex;
    endIndex = index + 1;
    return data[index & (N - 1)];
  }
  void Add(const T &value) {
    const size_t index = endIndex;
    data[index & (N - 1)] = value;
    if constexpr (VOLATILE_INDICES) {
      asm volatile("" ::: "memory");
    }
    endIndex = index + 1;
  }

  void RemoveFront(size_t count = 1) {
    assert(GetCount() >= count);
    if constexpr (VOLATILE_INDICES) {
      asm volatile("" ::: "memory");
    }
    startIndex = startIndex + count;
  }

  T &RemoveBack() {
    const size_t index = endIndex - 1;
    endIndex = index;
    return data[index & (N - 1)];
  }
  void RemoveBack(size_t count) {
    assert(GetCount() >= count);
    endIndex = endIndex - count;
  }

  T &Back(size_t fromEnd = 1) { return data[(endIndex - fromEnd) & (N - 1)]; }
  const T &Back(size_t fromEnd = 1) const {
    return data[(endIndex - fromEnd) & (N - 1)];
  }
  T &Front() {
    const size_t index = startIndex & (N - 1);
    if constexpr (VOLATILE_INDICES) {
      asm volatile("" ::: "memory");
    }
    return data[index];
  }
  const T &Front() const {
    const size_t index = startIndex & (N - 1);
    if constexpr (VOLATILE_INDICES) {
      asm volatile("" ::: "memory");
    }
    return data[index];
  }

  T &operator[](size_t n) { return data[(startIndex + n) & (N - 1)]; }
  const T &operator[](size_t n) const {
    return data[(startIndex + n) & (N - 1)];
  }

  friend Iterator<T> begin(CyclicQueue &q) {
    return Iterator{.i = q.startIndex, .data = q.data};
  }
  friend Iterator<const T> begin(const CyclicQueue &q) {
    return Iterator{.i = q.startIndex, .data = q.data};
  }
  friend size_t end(const CyclicQueue &q) { return q.endIndex; }

  size_t GetStartindex() const { return startIndex; }

private:
  using IndexType =
      std::conditional_t<VOLATILE_INDICES, volatile size_t, size_t>;

  IndexType startIndex = 0;
  IndexType endIndex = 0;

  T data[N];
};

//---------------------------------------------------------------------------
