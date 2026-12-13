//---------------------------------------------------------------------------

#pragma once
#include "../interval.h"
#include "dictionary.h"

//---------------------------------------------------------------------------

struct FullStenoMapDictionaryDataEntry;
struct StenoFullMapDictionaryDefinition;
struct StenoFullMapDictionaryStrokesDefinition;

//---------------------------------------------------------------------------

class StenoFullMapDictionary final : public StenoDictionary,
                                     public JavelinMallocAllocate {
public:
  StenoFullMapDictionary(const StenoFullMapDictionaryDefinition &definition);

  virtual StenoDictionaryLookupResult
  Lookup(const StenoDictionaryLookup &lookup) const;
  using StenoDictionary::Lookup;

  virtual const StenoDictionary *
  GetDictionaryForOutline(const StenoGetDictionaryForOutline &lookup) const;

  virtual void
  PrintEntriesWithPartialOutline(PrintPartialOutlineContext &context) const;

  virtual void PrintEntriesWithPrefix(PrintPrefixContext &context) const;

  virtual void ReverseLookup(StenoReverseDictionaryLookup &lookup) const;

  virtual bool CanRemove() const { return true; }
  virtual bool Remove(const char *dictionaryName, const StenoStroke *strokes,
                      size_t length);

  virtual const char *GetName() const;
  virtual void PrintInfo(int depth) const;
  virtual void PrintDictionary(PrintDictionaryContext &context) const;

  static void *
  operator new(size_t size,
               const StenoFullMapDictionaryDefinition &definition) noexcept;

private:
  struct HashStats {
    HashStats();

    size_t entries = 0;
    size_t totalProbes = 0;
    size_t maxProbe = 0;
    uint16_t histogram[256];

    void Update(size_t runLength);
    void Update(const HashStats &stats);
  };

  const StenoStroke mask;
  const uint8_t *const textBlock;
  const StenoFullMapDictionaryDefinition &definition;
  Interval<const void *> dataRange;

  // This is offset by 1 to simplify lookup code marginally.
  const StenoFullMapDictionaryStrokesDefinition *const strokes;

  const FullStenoMapDictionaryDataEntry *
  FindEntry(const StenoDictionaryLookup &lookup) const;

  const FullStenoMapDictionaryDataEntry *FindEntryInternal(
      const StenoDictionaryLookup &lookup,
      const StenoFullMapDictionaryStrokesDefinition &strokesDefinition) const;

  static const StenoFullMapDictionaryStrokesDefinition *
  CreateStrokeCache(StenoFullMapDictionary *object,
                    const StenoFullMapDictionaryDefinition &definition);
};

//---------------------------------------------------------------------------
