//---------------------------------------------------------------------------

#include "random.h"
#include <stdlib.h>

//---------------------------------------------------------------------------

uint32_t Random::GenerateUint32() {
  return uint32_t(rand()) ^ (uint32_t(rand()) << 10) ^ (uint32_t(rand()) << 20);
}

[[gnu::weak]] uint32_t Random::GenerateHardwareUint32() {
  return GenerateUint32();
}

//---------------------------------------------------------------------------
