//---------------------------------------------------------------------------

#include "power.h"

//---------------------------------------------------------------------------

[[gnu::weak]] bool Power::IsCharging() { return false; }
[[gnu::weak]] int Power::GetBatteryPercentage() { return 0; }
[[gnu::weak]] bool Power::IsBoardPowered() { return true; }
[[gnu::weak]] void Power::SetBoardPower(bool on) {}

[[gnu::weak]] int Power::GetBatteryCount() { return 0; }
[[gnu::weak]] bool Power::IsBatteryCharging(size_t index) { return false; }
[[gnu::weak]] int Power::GetBatteryPercentage(size_t index) { return 0; }

//---------------------------------------------------------------------------
