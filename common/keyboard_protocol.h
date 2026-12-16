//---------------------------------------------------------------------------

#pragma once
#include <stdint.h>

//---------------------------------------------------------------------------

class KeyboardProtocol {
public:
  KeyboardProtocol() = default;

  static KeyboardProtocol Default() { return KeyboardProtocol(-1); }
  static KeyboardProtocol Compatibility(int delay) {
    return KeyboardProtocol(delay);
  }

  bool Set(const char *commandLine);

  KeyboardProtocol Resolve(KeyboardProtocol other) const;

  bool IsDefault() const { return delay == -1; }
  bool IsCompatibility() const { return delay != -1; }
  int GetDelay() const { return delay < 0 ? 0 : delay; }

private:
  KeyboardProtocol(int32_t delay) : delay(delay) {}

  int32_t delay;
};

//---------------------------------------------------------------------------
