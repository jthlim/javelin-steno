//---------------------------------------------------------------------------

#include "pool_allocate.h"
#include "assert.h"
#include "mem.h"
#include <stddef.h>
#include <stdlib.h>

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

void *PoolAllocateData::Allocate(size_t blockSize, size_t size,
                                 size_t alignment) {
  assert(alignment > 0 && (alignment & (alignment - 1)) == 0);
  const size_t headerSize = AlignUp(sizeof(void *), alignment);
  size = AlignUp(size, alignment);
  assert(headerSize < blockSize && size <= blockSize - headerSize);
  if (headerSize >= blockSize || size > blockSize - headerSize) {
    return nullptr;
  }

  if (sizeRemaining < size) {
    void *newBlock = malloc(blockSize);
    if (!newBlock) {
      return nullptr;
    }
    *(void **)newBlock = data ? RecoverBlock(blockSize) : nullptr;
    data = (uint8_t *)newBlock + headerSize;
    sizeRemaining = blockSize - headerSize;
  }

  sizeRemaining -= size;
  void *result = data;
  data += size;
  return result;
}

//---------------------------------------------------------------------------
