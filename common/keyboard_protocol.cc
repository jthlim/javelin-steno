//---------------------------------------------------------------------------

#include "keyboard_protocol.h"
#include "javelin/ascii.h"
#include "javelin/clamp.h"
#include "javelin/console.h"
#include "javelin/str.h"

//---------------------------------------------------------------------------

bool KeyboardProtocol::Set(const char *commandLine) {
  const char *keyboardProtocol = Str::FindFirst(commandLine, ' ');
  if (!keyboardProtocol) {
    Console::Printf("ERR No keyboard protocol specified\n\n");
    return false;
  }

  ++keyboardProtocol;
  int newDelay = 0;
  if (Ascii::IsDecimalDigit(*keyboardProtocol)) {
    const char *p = Str::ParseInteger(&newDelay, keyboardProtocol, false);
    if (p) {
      if (*p) {
        ++p;
      }
      keyboardProtocol = p;
    }
  }

  if (Str::Eq(keyboardProtocol, "default")) {
    delay = -1;
  } else if (Str::Eq(keyboardProtocol, "compatibility")) {
    delay = newDelay;
  } else {
    Console::Printf("ERR Unable to set keyboard protocol: \"%s\"\n\n",
                    keyboardProtocol);
    return false;
  }

  Console::SendOk();
  return true;
}

//---------------------------------------------------------------------------

KeyboardProtocol KeyboardProtocol::Resolve(KeyboardProtocol other) const {
  return KeyboardProtocol(Max(delay, other.delay));
}

//---------------------------------------------------------------------------
