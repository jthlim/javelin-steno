//---------------------------------------------------------------------------

#pragma once
#include "bit.h"
#include "container/fast_iterable.h"
#include "container/list.h"
#include "container/sized_list.h"
#include <assert.h>

//---------------------------------------------------------------------------

enum StrokeKeyType : uint8_t {
  MASK,
  SEPARATOR,
  SEPARATOR_FOLLOW_MASK,
};

struct StrokeKey {
  union {
    struct {
      uint32_t c : 24;
      StrokeKeyType type;
    };
    uint32_t maskC;
  };
  uint32_t mask;

  bool IsSingleBit() const { return (mask & (mask - 1)) == 0; }
};
static_assert(sizeof(StrokeKey) == 8);

//---------------------------------------------------------------------------

struct StrokeBitIndex {
  enum {
    NUM,
    SL,
    TL,
    KL,
    PL,
    WL,
    HL,
    RL,
    A,
    O,
    STAR,
    E,
    U,
    FR,
    RR,
    PR,
    BR,
    LR,
    GR,
    TR,
    SR,
    DR,
    ZR,
    CARET,
    PLUS,

    STENOTYPE_COUNT = ZR + 1,
    EXTENDED_STENOTYPE_COUNT = PLUS + 1,

    SPECIAL = 31,
    NONE = -1
  };
};

struct StrokeMask {
  enum {
    NUM = 1u << StrokeBitIndex::NUM,
    SL = 1u << StrokeBitIndex::SL,
    TL = 1u << StrokeBitIndex::TL,
    KL = 1u << StrokeBitIndex::KL,
    PL = 1u << StrokeBitIndex::PL,
    WL = 1u << StrokeBitIndex::WL,
    HL = 1u << StrokeBitIndex::HL,
    RL = 1u << StrokeBitIndex::RL,
    A = 1u << StrokeBitIndex::A,
    O = 1u << StrokeBitIndex::O,
    STAR = 1u << StrokeBitIndex::STAR,
    E = 1u << StrokeBitIndex::E,
    U = 1u << StrokeBitIndex::U,
    FR = 1u << StrokeBitIndex::FR,
    RR = 1u << StrokeBitIndex::RR,
    PR = 1u << StrokeBitIndex::PR,
    BR = 1u << StrokeBitIndex::BR,
    LR = 1u << StrokeBitIndex::LR,
    GR = 1u << StrokeBitIndex::GR,
    TR = 1u << StrokeBitIndex::TR,
    SR = 1u << StrokeBitIndex::SR,
    DR = 1u << StrokeBitIndex::DR,
    ZR = 1u << StrokeBitIndex::ZR,
    CARET = 1u << StrokeBitIndex::CARET,
    PLUS = 1u << StrokeBitIndex::PLUS,

    ALL_STENOTYPE = (1u << StrokeBitIndex::STENOTYPE_COUNT) - 1,
    ALL_EXTENDED_STENOTYPE =
        (1u << StrokeBitIndex::EXTENDED_STENOTYPE_COUNT) - 1,

    SPECIAL = 1u << StrokeBitIndex::SPECIAL,
  };
};

// Upper 8 bits of StrokeMask determine the special type.
struct SpecialStrokeMask {
  enum {
    UNICODE = 0x8000'0000,

    TYPE = 0xff00'0000,
    DATA = 0x00ff'ffff,
  };
};

//---------------------------------------------------------------------------

// This represents all of the steno keys, where different keys (e.g. number,
// star, S) are represented by the *same* bits.
class StenoStroke {
public:
  StenoStroke() = default;

  constexpr StenoStroke(uint32_t keyState) : keyState(keyState) {}

  bool Set(const char *string);
  template <size_t N> StenoStroke(const char (&s)[N]) { Set(s); }

  bool IsEmpty() const { return keyState == 0; }
  bool IsNotEmpty() const { return keyState != 0; }

  // Buffer must be at least MAX_STRING_LENGTH characters wide.
  char *ToString(char *buffer) const;

  bool operator==(const StenoStroke &o) const { return keyState == o.keyState; }

  StenoStroke operator&(const StenoStroke &o) const {
    return StenoStroke(keyState & o.keyState);
  }
  StenoStroke operator|(const StenoStroke &o) const {
    return StenoStroke(keyState | o.keyState);
  }
  StenoStroke operator^(const StenoStroke &o) const {
    return StenoStroke(keyState ^ o.keyState);
  }

  void operator&=(const StenoStroke &o) { keyState &= o.keyState; }
  void operator|=(const StenoStroke &o) { keyState |= o.keyState; }
  void operator^=(const StenoStroke &o) { keyState ^= o.keyState; }

  StenoStroke operator~() const { return StenoStroke(~keyState); }

  constexpr uint32_t GetKeyState() const { return keyState; }

  uint32_t PopCount() const {
    return Bit<sizeof(keyState)>::PopCount(keyState);
  }
  uint32_t Hash() const { return StenoStroke::Hash(this, 1); }

  static uint32_t PopCount(const StenoStroke *strokes, size_t length);
  static uint32_t Hash(const StenoStroke *strokes, size_t length);
  static bool Equals(const StenoStroke *a, const StenoStroke *b,
                     size_t length) {
    assert(length != 0);
    do {
      if (*a++ != *b++) {
        return false;
      }
    } while (--length);
    return true;
  }

  static bool HasPartialOutline(const StenoStroke *outline,
                                const StenoStroke *strokes, size_t length,
                                size_t maxOffset) {
    const StenoStroke firstStroke = strokes[0];
    for (size_t i = 0; i <= maxOffset; ++i) {
      if (outline[i] == firstStroke) [[unlikely]] {
        if (Equals(strokes, outline + i, length)) {
          return true;
        }
      }
    }
    return false;
  }

  void CopyTo(StenoStroke *destination, size_t length) const {
    assert(length != 0);
    const StenoStroke *source = this;
    do {
      *destination++ = *source++;
    } while (--length);
  }

  // Generates a bitfield containing all bits in the strokes.
  //
  // This allows dictionaries to quick reject lookups
  static StenoStroke CalculateMask(const StenoStroke *strokes, size_t length) {
    StenoStroke mask = *strokes++;
    while (--length) {
      mask |= *strokes++;
    }
    return mask;
  }

  static void SetLanguage(const SizedList<StrokeKey> &keys);

  static constexpr size_t MAX_STRING_LENGTH = 94;

private:
  uint32_t keyState;

  static FastIterable<const StrokeKey> formatter;
  static FastIterable<const StrokeKey> parser;
  static List<StrokeKey> formatters;
  static List<StrokeKey> parsers;
};

static_assert(sizeof(StenoStroke) == 4);

//---------------------------------------------------------------------------
