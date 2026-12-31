//---------------------------------------------------------------------------

#pragma once
#include <stdint.h>

//---------------------------------------------------------------------------

class Unicode {
public:
  static uint32_t ToUpper(uint32_t c);
  static uint32_t ToLower(uint32_t c);

  static bool IsLetter(uint32_t c);
  static bool IsUpper(uint32_t c) { return ToLower(c) != c; }
};

//---------------------------------------------------------------------------
