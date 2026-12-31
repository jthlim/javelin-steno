//---------------------------------------------------------------------------

#pragma once
#include "dictionary.h"

//---------------------------------------------------------------------------

class BufferWriter;

//---------------------------------------------------------------------------

// Firmware implementation of https://github.com/jthlim/jeff-numbers.
class StenoJeffNumbersDictionary final : public StenoDictionary {
private:
  static constexpr size_t MAXIMUM_OUTLINE_LENGTH = 10;

  using super = StenoDictionary;

public:
  StenoJeffNumbersDictionary() : super(MAXIMUM_OUTLINE_LENGTH) {}

  virtual StenoDictionaryLookupResult
  Lookup(const StenoDictionaryLookup &lookup) const;
  using super::Lookup;

  virtual const StenoDictionary *
  GetDictionaryForOutline(const StenoGetDictionaryForOutline &lookup) const;
  using super::GetDictionaryForOutline;

  virtual const char *GetName() const;

  static StenoJeffNumbersDictionary instance;

private:
  StenoStroke GetDigits(BufferWriter &result, StenoStroke stroke) const;

  static bool ProcessYear(BufferWriter &result, int base);
};

//---------------------------------------------------------------------------
