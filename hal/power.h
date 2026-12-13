//---------------------------------------------------------------------------

#pragma once
#include <stddef.h>

//---------------------------------------------------------------------------

class Power {
public:
  static bool IsCharging();
  static int GetBatteryPercentage();
  static bool IsBoardPowered();
  static void SetBoardPower(bool on);

  static int GetBatteryCount();
  static bool IsBatteryCharging(size_t index);
  static int GetBatteryPercentage(size_t index);
};

//---------------------------------------------------------------------------
