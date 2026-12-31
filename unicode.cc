//---------------------------------------------------------------------------

#include "unicode.h"
#include "unicode_data.h"
#include <stddef.h>

//---------------------------------------------------------------------------

static uint32_t LookupCase(uint32_t c, const UnicodeCaseRun *data,
                           size_t length) {
  size_t left = 0;
  size_t right = length;
  while (left < right) {
    const size_t mid = (left + right) / 2;
    const uint32_t begin = data[mid].begin;

    if (c < begin) {
      right = mid;
    } else if (c > begin + data[mid].span) {
      left = mid + 1;
    } else {
      if (((c - begin) & (data[mid].step - 1)) != 0) {
        return c;
      }
      return uint16_t(c + data[mid].delta);
    }
  }
  return c;
}

template <typename T>
static bool LookupRange(uint32_t c, const T *data, size_t length) {
  size_t left = 0;
  size_t right = length;
  while (left < right) {
    const size_t mid = (left + right) / 2;
    if (c < data[mid].begin) {
      right = mid;
    } else if (c >= data[mid].end) {
      left = mid + 1;
    } else {
      return true;
    }
  }
  return false;
}

//---------------------------------------------------------------------------

uint32_t Unicode::ToUpper(uint32_t c) {
  if (c < 128) [[likely]] {
    if (c < 'a' || c > 'z') {
      return c;
    }
    return c + 'A' - 'a';
  }
  if (c >= 0x10000) {
    if (0x10428 <= c && c <= 0x1044f) {
      return c - 40;
    }
    return c;
  }
  return LookupCase(c, UPPER_DATA, sizeof(UPPER_DATA) / sizeof(*UPPER_DATA));
}

uint32_t Unicode::ToLower(uint32_t c) {
  if (c < 128) [[likely]] {
    if (c < 'A' || c > 'Z') {
      return c;
    }
    return c + 'a' - 'A';
  }
  if (c >= 0x10000) {
    if (0x10400 <= c && c <= 0x10427) {
      return c + 40;
    }
    return c;
  }
  return LookupCase(c, LOWER_DATA, sizeof(LOWER_DATA) / sizeof(*LOWER_DATA));
}

bool Unicode::IsLetter(uint32_t c) {
  if (c < 128) [[likely]] {
    c |= 0x20;
    return 'a' <= c && c <= 'z';
  }
  if (c < 0x10000) {
    return LookupRange(c, LETTER_BMP_DATA,
                       sizeof(LETTER_BMP_DATA) / sizeof(*LETTER_BMP_DATA));
  }
  return LookupRange(c, LETTER_NON_BMP_DATA,
                     sizeof(LETTER_NON_BMP_DATA) /
                         sizeof(*LETTER_NON_BMP_DATA));
}

//---------------------------------------------------------------------------
