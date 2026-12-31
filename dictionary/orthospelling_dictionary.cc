//---------------------------------------------------------------------------

#include "orthospelling_dictionary.h"
#include "../ascii.h"
#include "../unicode.h"
#include "../utf8_pointer.h"
#include "../writer.h"
#include "dictionary_definition.h"
#include "orthospelling_data.h"

//---------------------------------------------------------------------------

StenoOrthospellingDictionary::StenoOrthospellingDictionary(
    const OrthospellingData &data)
    : StenoDictionary(MAXIMUM_OUTLINE_LENGTH), data(data) {}

StenoOrthospellingDictionary::StenoOrthospellingDictionary(
    const StenoOrthospellingDictionaryDefinition &definition)
    : StenoDictionary(definition.maximumOutlineLength), data(definition.data) {}

StenoDictionaryLookupResult StenoOrthospellingDictionary::Lookup(
    const StenoDictionaryLookup &lookup) const {
  if ((lookup.mask & ~data.mask).IsNotEmpty()) {
    return StenoDictionaryLookupResult::CreateInvalid();
  }

  const OrthospellingData::Starter *starter =
      data.GetStarterDefinition(lookup.firstStroke);
  if (starter == nullptr) {
    return StenoDictionaryLookupResult::CreateInvalid();
  }

  for (size_t i = 1; i < lookup.length; ++i) {
    if (data.GetStarterDefinition(lookup.strokes[i]) != nullptr ||
        data.IsExit(lookup.strokes[i])) {
      return StenoDictionaryLookupResult::CreateInvalid();
    }
  }

  OrthospellingData::Context::LetterBuffer buffer;
  BufferWriter result;
  result.WriteString(starter->definition);

  const StenoStroke remainder = lookup.firstStroke & ~starter->activation.mask;
  if (remainder.IsNotEmpty()) {
    ProcessStroke(result, buffer, remainder);
  }

  for (size_t i = 1; i < lookup.length; ++i) {
    ProcessStroke(result, buffer, lookup.strokes[i]);
  }

  char *p = result.TerminateStringAndAdoptBuffer();
  TidyResult(p);

  return StenoDictionaryLookupResult::CreateDynamicString(p);
}

void StenoOrthospellingDictionary::ProcessStroke(
    BufferWriter &result, OrthospellingData::Context context,
    StenoStroke stroke) const {
  if (data.ResolveStroke(stroke, context)) {
    context.WriteToBuffer(result);
  }
}

const StenoDictionary *StenoOrthospellingDictionary::GetDictionaryForOutline(
    const StenoGetDictionaryForOutline &lookup) const {
  if ((lookup.mask & ~data.mask).IsNotEmpty()) {
    return nullptr;
  }

  const OrthospellingData::Starter *starter =
      data.GetStarterDefinition(lookup.firstStroke);
  if (starter == nullptr) {
    return nullptr;
  }

  for (size_t i = 1; i < lookup.length; ++i) {
    if (data.GetStarterDefinition(lookup.strokes[i]) != nullptr ||
        data.IsExit(lookup.strokes[i])) {
      return nullptr;
    }
  }

  return this;
}

const char *StenoOrthospellingDictionary::GetName() const { return data.name; }

void StenoOrthospellingDictionary::ReverseLookup(
    StenoReverseDictionaryLookup &lookup) const {
  // TODO: Implement if possible.
}

void StenoOrthospellingDictionary::PrintDictionary(
    PrintDictionaryContext &context) const {
  // Do nothing
}

void StenoOrthospellingDictionary::TidyResult(char *p) {
  if (!Str::Contains(p, '{')) {
    return;
  }

  // This code changes "{^}{-|}" sequence to capitalize the next letter inline.
  // It should have equivalent behavior, but cleaner paper tape display.
  bool capitalizeNext = false;
  Utf8Pointer s(p);
  Utf8Pointer d(p);

  for (;;) {
    uint32_t c = *s;
    if (c == '{') {
      const char *sRaw = s.GetRawPointer();
      if (sRaw != p && Str::HasPrefix(sRaw, "{^}{-|}") && sRaw[7] != '\0' &&
          !Ascii::IsWhitespace(sRaw[7])) {
        s = sRaw + 7;
        capitalizeNext = true;
        continue;
      }
    }
    if (capitalizeNext) {
      capitalizeNext = false;
      c = Unicode::ToUpper(c);
    }
    d.SetAndAdvance(c);
    if (c == 0) {
      break;
    }
    ++s;
  }
}

//---------------------------------------------------------------------------
