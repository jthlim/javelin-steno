//---------------------------------------------------------------------------

#pragma once
#include <stdint.h>

//---------------------------------------------------------------------------

class BootHid {
public:
  static void ConvertKeyboardToBoot(uint8_t (&out)[8], const uint8_t *in);
  static void ConvertKeyboardFromBoot(uint8_t (&out)[16], const uint8_t *in);
  static void ConvertMouseToBoot(uint8_t (&out)[3], const uint8_t *in);
  static void ConvertMouseFromBoot(uint8_t (&out)[12], const uint8_t *in);
};

//---------------------------------------------------------------------------
