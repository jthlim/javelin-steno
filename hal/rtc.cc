//---------------------------------------------------------------------------

#include "rtc.h"
#include "../ascii.h"
#include "../button_script_manager.h"
#include "../clock.h"
#include "../console.h"
#include "../str.h"

//---------------------------------------------------------------------------

class Console;

//---------------------------------------------------------------------------

RTC RTC::instance;

//---------------------------------------------------------------------------

[[gnu::weak]] bool RTC::HasValidDateTime() { return DefaultHasValidDateTime(); }
[[gnu::weak]] DateTime RTC::GetDateTime() { return DefaultGetDateTime(); }
[[gnu::weak]] void RTC::SetDateTime(const DateTime &dateTime) {
  DefaultSetDateTime(dateTime);
}

bool RTC::DefaultHasValidDateTime() { return instance.isValid; }

uint32_t RTC::GetMillisecondsSinceLastSet() {
  return Clock::GetMilliseconds() - instance.setTime;
}

DateTime RTC::DefaultGetDateTime() {
  return instance.dateTime.AddSeconds(GetMillisecondsSinceLastSet() / 1000);
}

void RTC::DefaultSetDateTime(const DateTime &dateTime) {
  instance.dateTime = dateTime;
  instance.isValid = true;
  instance.setTime = Clock::GetMilliseconds();
  ButtonScriptManager::ExecuteScript(ButtonScriptId::RTC_UPDATE);
}

void RTC::PrintDateTimeValid_Binding() {
  Console::Printf("%d\n", HasValidDateTime());
}

void RTC::PrintDateTime_Binding() {
  const DateTime dateTime = GetDateTime();
  dateTime.Printf(*ConsoleWriter::GetActiveWriter(), "%Y-%m-%d %H:%M:%S\n");
}

void RTC::SetDateTime_Binding(void *context, const char *commandLine) {
  const char *p = Str::FindFirst(commandLine, ' ');
  int dayOfWeek = 0;

  if (!p) {
    Console::Printf("ERR Missing parameters\n\n");
    return;
  }
  for (int i = 0; i < 7; ++i) {
    if (Str::HasPrefix(p + 1, DateTime::SHORT_DAY_NAMES[i])) {
      dayOfWeek = i;
      p = Str::FindFirst(p + 1, ' ');
      if (!p) {
        Console::Printf("ERR Missing parameters\n\n");
        return;
      }
      break;
    }
  }

  int parsedValues[6];
  for (int i = 0; i < 6; ++i) {
    while (!Ascii::IsDecimalDigit(*p)) {
      if (*p == '\0') {
        if (i == 1) {
          // Try to use it as a unix timestamp.
          SetDateTime(DateTime::Create(parsedValues[0], 0));
          Console::SendOk();
        } else {
          Console::Printf("ERR Missing parameters\n\n");
        }
        return;
      }
      ++p;
    }
    p = Str::ParseInteger(&parsedValues[i], p, false);
    if (!p) {
      Console::Printf("ERR Missing parameters\n\n");
      return;
    }
  }
  int timeZoneSeconds = 0;
  if (*p == '-' || *p == '+') {
    const int sign = *p == '-' ? -1 : 1;
    int timeZone;
    p = Str::ParseInteger(&timeZone, p + 1, false);
    if (!p) {
      Console::Printf("ERR Unable to parse timezone\n\n");
      return;
    }
    const int timeZoneHours = timeZone / 100;
    const int timeZoneMinutes = timeZone % 100;
    timeZoneSeconds = sign * (timeZoneHours * 60 + timeZoneMinutes) * 60;
  }

  SetDateTime(DateTime{
      .seconds = uint8_t(parsedValues[5]),
      .minutes = uint8_t(parsedValues[4]),
      .hours = uint8_t(parsedValues[3]),
      .dayOfWeek = uint8_t(dayOfWeek),
      .day = uint8_t(parsedValues[2]),
      .month = uint8_t(parsedValues[1]),
      .year = uint16_t(parsedValues[0]),
      .timezoneSeconds = timeZoneSeconds,
  });

  Console::SendOk();
}

void RTC::AddConsoleCommands(Console &console) {
  console.RegisterCommand("set_date_time",
                          "Sets the current date & time, e.g. "
                          "\"set_date_time Thu 2026-05-15 17:30:15\"",
                          &SetDateTime_Binding, nullptr);
}

//---------------------------------------------------------------------------
