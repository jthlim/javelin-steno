//---------------------------------------------------------------------------

#include "ascii.h"
#include <stddef.h>

//---------------------------------------------------------------------------

int Ascii::GetHexValue(uint32_t c) {
  if ('0' <= c && c <= '9') {
    return c - '0';
  }
  c |= 0x20;
  if ('a' <= c && c <= 'f') {
    return c - 'a' + 10;
  }
  return -1;
}

bool Ascii::IsLetter(uint32_t c) {
  c |= 0x20;
  return 'a' <= c && c <= 'z';
}

bool Ascii::IsWordCharacter(uint32_t c) {
  if (c == '_') {
    return true;
  }
  if ('0' <= c && c <= '9') {
    return true;
  }
  c |= 0x20;
  return 'a' <= c && c <= 'z';
}

//---------------------------------------------------------------------------
