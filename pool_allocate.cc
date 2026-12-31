//---------------------------------------------------------------------------

#include "pool_allocate.h"
#include "assert.h"
#include "mem.h"
#include <stddef.h>
#include <stdlib.h>

//---------------------------------------------------------------------------

constexpr size_t POOL_ALIGNMENT = alignof(max_align_t);
constexpr size_t HEADER_SIZE =
    (sizeof(void *) + POOL_ALIGNMENT - 1) & -POOL_ALIGNMENT;

//---------------------------------------------------------------------------

void PoolAllocateData::Reset(size_t blockSize) {
  if (!data) {
    return;
  }
  void *block = RecoverBlock(blockSize);
  while (block) {
    void *previous = *(void **)block;
    free(block);
    block = previous;
  }
  data = nullptr;
  sizeRemaining = 0;
}

void *PoolAllocateData::Allocate(size_t blockSize, size_t size) {
  size = AlignUp(size, POOL_ALIGNMENT);
  assert(size <= blockSize - HEADER_SIZE);
  if (size > blockSize - HEADER_SIZE) {
    return nullptr;
  }

  if (sizeRemaining < size) {
    void *newBlock = malloc(blockSize);
    if (!newBlock) {
      return nullptr;
    }
    *(void **)newBlock = data ? RecoverBlock(blockSize) : nullptr;
    data = (uint8_t *)newBlock + HEADER_SIZE;
    sizeRemaining = blockSize - HEADER_SIZE;
  }

  sizeRemaining -= size;
  void *result = data;
  data += size;
  return result;
}

//---------------------------------------------------------------------------
