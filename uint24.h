//---------------------------------------------------------------------------

#pragma once
#include "cast.h"
#include <stdint.h>

//---------------------------------------------------------------------------

struct Uint24 {
  static constexpr Uint24 Create(uint32_t v) {
    return Uint24{.b = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16)}};
  }

#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
  uint32_t ToUint32() const { return Cast<uint32_t>::Read(b) & 0xffffff; }
#else
  uint32_t ToUint32() const { return b[0] | (b[1] << 8) | (b[2] << 16); }
#endif

  uint8_t b[3];
};

static_assert(alignof(Uint24) == 1);
static_assert(sizeof(Uint24) == 3);
static_assert(sizeof(Uint24[2]) == 6);

//---------------------------------------------------------------------------
