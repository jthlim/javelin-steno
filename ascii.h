//---------------------------------------------------------------------------

#pragma once
#include <stdint.h>

//---------------------------------------------------------------------------

class Ascii {
public:
  static uint32_t ToUpper(uint32_t c) {
    if (c < 'a' || c > 'z') {
      return c;
    }
    return c + 'A' - 'a';
  }

  static uint32_t ToLower(uint32_t c) {
    if (c < 'A' || c > 'Z') {
      return c;
    }
    return c + 'a' - 'A';
  }

  static bool IsDecimalDigit(uint32_t c) { return '0' <= c && c <= '9'; }
  static bool IsBinaryDigit(uint32_t c) { return '0' <= c && c <= '1'; }
  static bool IsLetter(uint32_t c);
  static bool IsUpper(uint32_t c) { return ToLower(c) != c; }

  static int GetHexValue(uint32_t c);
  static int GetBinaryValue(uint32_t c) {
    if (!IsBinaryDigit(c)) {
      return -1;
    }
    return c - '0';
  }
  static int GetDecimalValue(uint32_t c) {
    if (!IsDecimalDigit(c)) {
      return -1;
    }
    return c - '0';
  }

  // Returns true for ASCII whitespace characters:
  //
  // * Space (ASCII 32)
  // * Horizontal Tab (ASCII 9, '\t')
  // * Newline (ASCII 10, '\n')
  // * Vertical Tab (ASCII 11, '\v')
  // * Form Feed (ASCII 12, '\f')
  // * Carriage Return (ASCII 13, '\r')
  static bool IsWhitespace(uint32_t c) {
    return c == ' ' || (9 <= c && c <= 13);
  }

  static bool IsWordCharacter(uint32_t c);
};

//---------------------------------------------------------------------------
