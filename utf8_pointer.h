//---------------------------------------------------------------------------

#pragma once
#include "str.h"

//---------------------------------------------------------------------------

class Utf8 {
public:
  static size_t Length(const char *p);
};

//---------------------------------------------------------------------------

class Utf8Pointer {
public:
  Utf8Pointer() = default;
  Utf8Pointer(const char *p) : p((uint8_t *)p) {}
  Utf8Pointer(const uint8_t *p) : p((uint8_t *)p) {}

  uint32_t operator*() const {
    if (*p < 0x80) [[likely]] {
      return *p;
    }
    return Read();
  }
  Utf8Pointer &operator++() {
    p += DECODE_TABLE[*p];
    return *this;
  }
  Utf8Pointer operator++(int) {
    Utf8Pointer snapshot(p);
    operator++();
    return snapshot;
  }

  Utf8Pointer &operator--() {
    while ((*--p & 0xc0) == 0x80) {
    }

    return *this;
  }
  Utf8Pointer operator--(int) {
    Utf8Pointer snapshot(p);
    operator--();
    return snapshot;
  }

  void SetAndAdvance(uint32_t c);
  void SetAsciiAndAdvance(uint8_t c) { *p++ = c; }
  void AdvanceBytes(size_t n) { p += n; }
  void SetTerminatingNull() { *p = '\0'; }
  static uint32_t BytesForCharacterCode(uint32_t c);

  bool operator<(const char *other) const { return p < (const uint8_t *)other; }

  char *GetRawPointer() const { return (char *)p; }

  bool IsEndOfString() const { return *p == '\0'; }

  size_t ByteLength() const { return Str::Length(p); }
  size_t CharacterLength() const { return Utf8::Length((const char *)p); }

private:
  uint8_t *p;

  static const uint8_t DECODE_TABLE[];

  uint32_t Read() const;
};

//---------------------------------------------------------------------------

inline void Utf8Pointer::SetAndAdvance(uint32_t c) {
  if (c < 0x80) [[likely]] {
    *p = c;
    ++p;
  } else if (c < 0x800) {
    p[0] = 0xc0 | (c >> 6);
    p[1] = 0x80 | (c & 0x3f);
    p += 2;
  } else if (c < 0x10000) {
    p[0] = 0xe0 | (c >> 12);
    p[1] = 0x80 | ((c >> 6) & 0x3f);
    p[2] = 0x80 | (c & 0x3f);
    p += 3;
  } else {
    p[0] = 0xf0 | (c >> 18);
    p[1] = 0x80 | ((c >> 12) & 0x3f);
    p[2] = 0x80 | ((c >> 6) & 0x3f);
    p[3] = 0x80 | (c & 0x3f);
    p += 4;
  }
}

//---------------------------------------------------------------------------
