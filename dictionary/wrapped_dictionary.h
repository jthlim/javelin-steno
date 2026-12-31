//---------------------------------------------------------------------------

#pragma once
#include "dictionary.h"

//---------------------------------------------------------------------------

class StenoWrappedDictionary : public StenoDictionary {
private:
  using super = StenoDictionary;

public:
  StenoWrappedDictionary(StenoDictionary *dictionary);

  virtual StenoDictionaryLookupResult
  Lookup(const StenoDictionaryLookup &lookup) const;
  using super::Lookup;

  virtual const StenoDictionary *
  GetDictionaryForOutline(const StenoGetDictionaryForOutline &lookup) const;
  using super::GetDictionaryForOutline;

  virtual void
  GetDictionariesForOutline(List<const StenoDictionary *> &results,
                            const StenoDictionaryLookup &lookup) const;
  using super::GetDictionariesForOutline;

  virtual void PrintEntriesWithPartialOutline(
      PrintPartialOutlineContext &context) const final;

  virtual void PrintEntriesWithPrefix(PrintPrefixContext &context) const;

  virtual void ReverseLookup(StenoReverseDictionaryLookup &lookup) const;

  virtual bool Remove(const char *dictionaryName, const StenoStroke *strokes,
                      size_t length);

  virtual void SetParentRecursively(StenoDictionary *parent) final;
  virtual void OnLookupDataChanged();

  virtual const char *GetName() const = 0;

  virtual void PrintInfo(int depth) const;
  virtual void PrintDictionary(PrintDictionaryContext &context) const;

  virtual void ListDictionaries() const;
  virtual bool EnableDictionary(const char *name);
  virtual bool DisableDictionary(const char *name);
  virtual bool ToggleDictionary(const char *name);
  virtual void EnableAllDictionaries();
  virtual void DisableAllDictionaries();

private:
  StenoDictionary *const lookupDictionary;
  StenoDictionary *const dictionary;

  virtual StenoDictionary *GetLookupDictionary() final {
    return lookupDictionary;
  }
};

//---------------------------------------------------------------------------
