//---------------------------------------------------------------------------

#include "segment.h"
#include "ascii.h"
#include "state.h"
#include "str.h"
#include "writer.h"
#include <assert.h>

//---------------------------------------------------------------------------

bool StenoSegment::ContainsKeyCode() const {
  return Str::ContainsKeyCode(lookup.GetText());
}

bool StenoSegment::HasCommand() const {
  return Str::FindFirst(lookup.GetText(), '{');
}

inline bool StenoSegment::IsPunctuationCommand(const char *start,
                                               const char *end) {
  if (end != start + 1) {
    return false;
  }
  switch (*start) {
  case '.':
  case '?':
  case '!':
  case ',':
  case ':':
  case ';':
    return true;
  default:
    return false;
  }
}

inline bool StenoSegment::IsEmptyCommand(const char *start, const char *end) {
  return start == end;
}

inline bool StenoSegment::IsPrefixCommand(const char *start, const char *end) {
  return end[-1] == '^';
}

inline bool StenoSegment::IsSuffixCommand(const char *start, const char *end) {
  return *start == '^';
}

inline bool StenoSegment::IsCapitalizationCommand(const char *start,
                                                  const char *end) {
  switch (start[1]) {
  case '|':
    return start[0] == '~' || start[0] == '-';

  case '}':
    return start[0] == '>' || start[0] == '<';

  default:
    return false;
  }
}

inline bool StenoSegment::IsCaseModifierCommand(const char *start,
                                                const char *end) {
  return *start == '<' || *start == '>';
}

inline bool StenoSegment::IsFingerSpellingCommand(const char *start,
                                                  const char *end) {
  return *start == '&';
}

inline bool StenoSegment::IsKeyCodeCommand(const char *start, const char *end) {
  return *start == '#';
}

SegmentHistoryRequirements StenoSegment::GetHistoryRequirements() const {
  if (!HasCommand()) {
    return SegmentHistoryRequirements::NONE;
  }
  const char *text = lookup.GetText();

  SegmentHistoryRequirements result = SegmentHistoryRequirements::NONE;

  bool hasLiteral = false;
  for (;;) {
    // Skip whitespace at the start.
    for (;;) {
      if (*text == '\0') {
        return result;
      }
      if (!Ascii::IsWhitespace(*text)) {
        break;
      }
      ++text;
    }

    if (text[0] == '{') [[unlikely]] {
      // Handle commands.
      const char *start = text + 1;
      const char *end = start;

      for (;;) {
        if (*end == '\0') [[unlikely]] {
          return result;
        }
        if (*end == '}') [[unlikely]] {
          break;
        }
        if (*end == '\\') [[unlikely]] {
          if (end[1] == '\0') {
            return result;
          }
          end += 2;
        } else {
          ++end;
        }
      }

      if (IsEmptyCommand(start, end)) {
        // Do nothing.. empty command.
      } else if (IsSuffixCommand(start, end)) {
        if (!hasLiteral) {
          result = SegmentHistoryRequirements::FIRST_NON_COMMAND;
        }
      } else if (IsCaseModifierCommand(start, end)) {
        // Do nothing
      } else if (IsPunctuationCommand(start, end)) {
        // Do nothing
      } else if (IsPrefixCommand(start, end)) {
        // Do nothing
      } else if (IsCapitalizationCommand(start, end)) {
        // Do nothing
      } else if (IsFingerSpellingCommand(start, end)) {
        // Do nothing
      } else if (IsKeyCodeCommand(start, end)) {
        // Do nothing
      } else {
        // Unhandled command, do nothing.
        return SegmentHistoryRequirements::ALL;
      }

      text = end + 1;

    } else {
      // Handle literals.
      hasLiteral = true;

      // Skip all text.
      for (;;) {
        if (*text == '\0') [[unlikely]] {
          return result;
        }
        if (*text == '{') [[unlikely]] {
          break;
        }
        if (*text == '\\') [[unlikely]] {
          if (text[1] == '\0') [[unlikely]] {
            return result;
          }
          text += 2;
        } else {
          ++text;
        }
      }
    }
  }
}

//---------------------------------------------------------------------------

StenoSegmentList::StenoSegmentList(size_t maximumSize) {
  count = 0;
  data = (StenoSegment *)malloc(sizeof(StenoSegment) * maximumSize);
}

StenoSegmentList::~StenoSegmentList() {
  for (size_t i = 0; i < count; ++i) {
    (*this)[i].lookup.Destroy();
  }
  free((void *)data);
}

size_t
StenoSegmentList::GetCommonStartingSegmentsCount(const StenoSegmentList &a,
                                                 const StenoSegmentList &b) {
  const size_t limit =
      a.GetCount() < b.GetCount() ? a.GetCount() : b.GetCount();

  size_t commonPrefixCount = 0;
  for (; commonPrefixCount < limit; ++commonPrefixCount) {
    if (a[commonPrefixCount].lookup == b[commonPrefixCount].lookup) {
      continue;
    }
    if (!Str::Eq(a[commonPrefixCount].lookup.GetText(),
                 b[commonPrefixCount].lookup.GetText())) {
      break;
    }
  }

  // For commands to work, check if the next segment has a command in it.
  // Handle common cases of punctuation, suffixes and prefixes.
  SegmentHistoryRequirements requirements = SegmentHistoryRequirements::NONE;

  for (size_t i = commonPrefixCount; i < a.GetCount(); ++i) {
    const SegmentHistoryRequirements aRequirements =
        a[i].GetHistoryRequirements();
    if (aRequirements == SegmentHistoryRequirements::ALL) {
      return 0;
    }
    if (aRequirements > requirements) {
      requirements = aRequirements;
    }
  }

  for (size_t i = commonPrefixCount; i < b.GetCount(); ++i) {
    const SegmentHistoryRequirements bRequirements =
        b[i].GetHistoryRequirements();
    if (bRequirements == SegmentHistoryRequirements::ALL) {
      return 0;
    }
    if (bRequirements > requirements) {
      requirements = bRequirements;
    }
  }

  switch (requirements) {
  case SegmentHistoryRequirements::ALL:
    return 0;
  case SegmentHistoryRequirements::NONE:
    return commonPrefixCount;
  case SegmentHistoryRequirements::FIRST_NON_COMMAND:
    while (commonPrefixCount > 0) {
      --commonPrefixCount;
      if (!a[commonPrefixCount].HasCommand()) {
        break;
      }
    }
    break;
  }
  return commonPrefixCount;
}

size_t StenoSegmentList::GetWordStartingSegmentIndex(size_t endIndex) const {
  if (!endIndex) {
    return 0;
  }

  size_t index = endIndex;

  // Special case trailing spaces.
  while (index && Str::IsWordSeparator((*this)[index].lookup.GetText())) {
    --index;
  }

  while (index) {
    if (Str::IsFingerSpellingCommand((*this)[index].lookup.GetText())) {
      // In the case of finger spelling, keep consuming until all finger
      // spelling used.

      for (;;) {
        if (!Str::IsFingerSpellingCommand(
                (*this)[index - 1].lookup.GetText())) {
          break;
        }

        --index;
        if (index == 0) {
          return 0;
        }
      }
    } else {
      if (Str::HasPrefix((*this)[index].lookup.GetText(), "{^")) {
        --index;
        continue;
      }
    }

    const char *previousLookup = (*this)[index - 1].lookup.GetText();
    if (Str::HasSuffix(previousLookup, "^}") &&
        !Str::IsWordSeparator(previousLookup)) {
      --index;
      continue;
    }
    break;
  }

  return index;
}

bool StenoSegmentList::HasManualStateChange(size_t startIndex) const {
  for (const StenoSegment &segment : Skip(startIndex)) {
    if (segment.state->isManualStateChange) {
      return true;
    }
  }
  return false;
}

//---------------------------------------------------------------------------

StenoTokenizer::StenoTokenizer(const StenoSegmentList &list,
                               size_t startingOffset, size_t startingStrokeId)
    : list(list), elementIndex(startingOffset),
      startingStrokeId(startingStrokeId) {
  if (list.IsEmpty()) [[unlikely]] {
    p = nullptr;
    return;
  }

  const StenoSegment &segment = list[elementIndex++];
  nextState = segment.state;
  currentSegment = &segment;
  p = segment.lookup.GetText();

  if (const int c = *p; c == '\0' || c == ' ') [[unlikely]] {
    PrepareNextP(p);
  }
}

StenoToken StenoTokenizer::GetNext() {
  assert(p != nullptr);
  const char *start = p;
  const char *workingP = p;
  if (*workingP == '{') [[unlikely]] {
    while (*workingP != '}') [[likely]] {
      if (*workingP == '\0') [[unlikely]] {
        // Unterminated command... drop it.
        start = workingP;
        goto UpdatePAndReturnSpan;
      }
      if (workingP[0] == '\\') [[unlikely]] {
        if (workingP[1] != '\0') [[likely]] {
          workingP += 2;
          continue;
        }
      }
      ++workingP;
    }
    ++workingP;
  } else {
    for (;;) {
      // switch (*workingP) {
      // case '\0':
      // case ' ':
      // case '{':
      //   goto UpdatePAndReturnSpan;

      // case '\\':
      //   if (workingP[1] == '\0') {
      //     p = workingP + 1;
      //     goto ReturnSpan;
      //   }
      //   workingP += 2;
      //   break;

      // [[likely]] default:
      //   ++workingP;
      // }

      const int c = *workingP++;
      asm volatile("" : "+r"(workingP));

      // Combine c == '\0' and c == ' ' into a single check.
      if ((c | 32) == 32) [[unlikely]] {
        goto DecWorkingPAndReturnSpan;
      }
      // Do precheck for '{' (0x5c) and '\\' (0x7b)
      if ((c & 0x58) == 0x58) [[unlikely]] {
        if (c == '{') [[unlikely]] {
          goto DecWorkingPAndReturnSpan;
        }
        if (c == '\\') [[unlikely]] {
          if (*workingP == '\0') {
            goto UpdatePAndReturnSpan;
          }
          ++workingP;
        }
      }
    }

  DecWorkingPAndReturnSpan:
    --workingP;
  }

UpdatePAndReturnSpan:
  const bool isLastToken = elementIndex == list.GetCount();
  const size_t tokenId = currentSegment->GetStrokeIndex(list[0].state) +
                         currentSegment->strokeLength + startingStrokeId;
  const StenoState *state = nextState;
  nextState = nullptr;
  PrepareNextP(workingP);
  return StenoToken(start, workingP, state, tokenId, isLastToken);
}

void StenoTokenizer::PrepareNextP(const char *p) {
  for (;;) {
    while (*p == ' ') [[unlikely]] {
      ++p;
    }
    if (*p != '\0') [[unlikely]] {
      this->p = p;
      return;
    }
    if (elementIndex == list.GetCount()) [[unlikely]] {
      this->p = nullptr;
      return;
    }

    const StenoSegment &segment = list[elementIndex++];
    p = segment.lookup.GetText();
    nextState = segment.state;
    currentSegment = &segment;
  }
}

//---------------------------------------------------------------------------

void StenoSegmentList::WriteToBuffer(BufferWriter &buffer) {
  for (const StenoSegment &segment : *this) {
    if (buffer.IsNotEmpty()) {
      buffer.WriteByte(' ');
    }
    const char *text = segment.lookup.GetText();
    while (*text == ' ') {
      ++text;
    }
    buffer.WriteString(text);
  }
  buffer.WriteByte(0);
}

//---------------------------------------------------------------------------
//---------------------------------------------------------------------------

#include "dictionary/compact_map_dictionary.h"
#include "dictionary/test_dictionary.h"
#include "engine.h"
#include "orthography.h"
#include "segment_builder.h"
#include "str.h"
#include "system.h"
#include "unit_test.h"

TEST_BEGIN("Segment tests") {
  StenoSegmentBuilder history;
  // spellchecker: disable
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("-G"), StenoState());
  // spellchecker: enable

  StenoSegmentList segments(16);
  StenoSystem system;
  const StenoCompiledOrthography compiledOrthography(
      StenoOrthography::emptyOrthography);
  StenoCompactMapDictionary *dictionary = new (TestDictionary::definition)
      StenoCompactMapDictionary(TestDictionary::definition);
  StenoEngine engine(*dictionary, &system, compiledOrthography);
  BuildSegmentContext context(segments, engine);

  history.CreateSegments(context);

  StenoTokenizer tokenizer(segments, 0, 0);

  assert(tokenizer.HasMore());
  assert(Str::Eq(tokenizer.GetNext().text, "test"));
  assert(tokenizer.HasMore());
  assert(Str::Eq(tokenizer.GetNext().text, "{^ing}"));
  assert(!tokenizer.HasMore());

  delete dictionary;
}
TEST_END

TEST_BEGIN(
    "Segment: GetWordStartingSegmentIndex handles fingerspelling at start") {
  StenoSegmentList segments(4);
  const StenoState state{};
  segments.Add(
      StenoSegment(1, SegmentLookupType::DIRECT, &state,
                   StenoDictionaryLookupResult::CreateStaticString("{&a}")));
  segments.Add(
      StenoSegment(1, SegmentLookupType::DIRECT, &state,
                   StenoDictionaryLookupResult::CreateStaticString("{&b}")));

  assert(segments.GetWordStartingSegmentIndex(1) == 0);
}
TEST_END

//---------------------------------------------------------------------------
