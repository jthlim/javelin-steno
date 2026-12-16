//---------------------------------------------------------------------------

#include "boot_hid.h"
#include "javelin/bit.h"
#include "javelin/clamp.h"
#include <stddef.h>
#include <string.h>

//---------------------------------------------------------------------------

static void KeyboardBitfieldToIndexHelper(uint8_t *out, size_t &outputIndex,
                                          uint32_t bitField,
                                          uint32_t bitOffset) {
  while (bitField != 0) {
    if (outputIndex >= 8) {
      return;
    }
    size_t index =
        bitOffset + Bit<sizeof(uint32_t)>::CountTrailingZeros(bitField);
    out[outputIndex++] = index;

    // Pull off the lowest bit.
    bitField &= bitField - 1;
  }
}

//---------------------------------------------------------------------------

// Javelin uses the following keyboard descriptor:
//   bool        0: Bitfield 0xe0 - 0xe7 (modifiers)
//   bool   1 - 13: Bitfield 0x00 - 0x67
//   uint8 14 & 15: HID Array, 8 bit index
// Total: 16 bytes
//
// USB boot keyboard record has format:
//   uint8 0:     Bitfield 0xe0 - 0xe7 (modifiers)
//   uint8 1:     Reserved (0x00)
//   uint8 2 - 7: HID Array, 8 bit index
// Total: 8 bytes
void BootHid::ConvertKeyboardToBoot(uint8_t (&out)[8],
                                           const uint8_t *in) {
  // Copy across the modifier bits.
  out[0] = in[0];
  out[1] = 0;
  size_t outputIndex = 2;

  uint32_t mask;
  memcpy(&mask, in + 1, sizeof(mask));
  KeyboardBitfieldToIndexHelper(out, outputIndex, mask, 0);
  memcpy(&mask, in + 5, sizeof(mask));
  KeyboardBitfieldToIndexHelper(out, outputIndex, mask, 32);
  memcpy(&mask, in + 9, sizeof(mask));
  KeyboardBitfieldToIndexHelper(out, outputIndex, mask, 64);
  mask = in[13];
  KeyboardBitfieldToIndexHelper(out, outputIndex, mask, 96);

  if (outputIndex < 8 && in[14] != 0) {
    out[outputIndex++] = in[14];
    if (outputIndex < 8 && in[15] != 0) {
      out[outputIndex++] = in[15];
    }
  }

  while (outputIndex < 8) {
    out[outputIndex++] = 0;
  }
}

void BootHid::ConvertKeyboardFromBoot(uint8_t (&out)[16],
                                             const uint8_t *in) {
  memset(out, 0, sizeof(out));
  out[0] = in[0];

  size_t byteIndex = 14;

  for (size_t i = 2; i < 8; ++i) {
    const uint32_t scanCode = in[i];
    if (scanCode == 0) {
      continue;
    }

    if (scanCode < 0x68) {
      out[1 + scanCode / 8] |= 1 << (scanCode & 7);
    } else {
      if (byteIndex < 16) {
        out[byteIndex++] = scanCode;
      }
    }
  }
}

//---------------------------------------------------------------------------

// Javelin uses the following mouse descriptor:
//   bool    0 - 3: Bitfield of mouse buttons 0-31
//   int16   4 - 5: ∆x
//   int16   6 - 7: ∆y
//   int16   8 - 9: ∆vwheel
//   int16 10 - 11: ∆hwheel
// Total: 12 bytes
//
// USB boot mouse record has format:
//   bool 0: Bitfield of mouse buttons 0-2
//   int8 1: ∆x
//   int8 2: ∆y
// Total: 3 bytes
void BootHid::ConvertMouseToBoot(uint8_t (&out)[3], const uint8_t *in) {
  out[0] = in[0];
  const int16_t x = in[4] | (in[5] << 8);
  out[1] = Clamp(x, -128, 127);
  const int16_t y = in[6] | (in[7] << 8);
  out[2] = Clamp(y, -128, 127);
}

void BootHid::ConvertMouseFromBoot(uint8_t (&out)[12],
                                          const uint8_t *in) {
  out[0] = in[0];
  out[1] = 0;
  out[2] = 0;
  out[3] = 0;
  const int dx = int8_t(in[1]);
  out[4] = dx;
  out[5] = dx >> 8;
  const int dy = int8_t(in[2]);
  out[6] = dy;
  out[7] = dy >> 8;
  out[8] = 0;
  out[9] = 0;
  out[10] = 0;
  out[11] = 0;
}

//---------------------------------------------------------------------------
