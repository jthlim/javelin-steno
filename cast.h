//---------------------------------------------------------------------------

#pragma once
#include <string.h>

//---------------------------------------------------------------------------

template <typename T> struct Cast {
  static T Read(const void *p) {
    T result;
    memcpy(&result, p, sizeof(T));
    return result;
  }

  static void Write(void *p, T value) { memcpy(p, &value, sizeof(T)); }
};

//---------------------------------------------------------------------------