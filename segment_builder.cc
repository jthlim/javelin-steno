//---------------------------------------------------------------------------

#include "segment_builder.h"
#include "dictionary/dictionary.h"
#include "engine.h"
#include "orthography.h"
#include "segment.h"
#include "state.h"
#include "str.h"
#include "stroke_history.h"
#include "unicode.h"
#include "utf8_pointer.h"
#include "writer.h"

//---------------------------------------------------------------------------

BuildSegmentContext::BuildSegmentContext(StenoSegmentList &segments,
                                         StenoEngine &engine)
    : segments(segments), engine(engine), dictionary(engine.GetDictionary()),
      orthography(engine.GetOrthography()),
      maximumOutlineLength(dictionary.GetMaximumOutlineLength()) {}

void BuildSegmentContext::SetSegmentCount(size_t count) {
  assert(count < segments.GetCount());

  for (size_t i = count; i < segments.GetCount(); ++i) {
    segments[i].lookup.Destroy();
  }
  segments.SetCount(count);
}

//---------------------------------------------------------------------------

void StenoSegmentBuilder::TransferStartFrom(const StenoSegmentBuilder &source,
                                            size_t count) {
  if (count) {
    source.strokes->CopyTo(strokes, count);
    source.states->CopyTo(states, count);
  }
  hasModifiedStrokeHistory = false;
}

void StenoSegmentBuilder::TransferFrom(const StenoStrokeHistory &source,
                                       size_t sourceStrokeCount,
                                       size_t maxCount) {
  const size_t offset =
      sourceStrokeCount <= maxCount ? 0 : sourceStrokeCount - maxCount;
  count = sourceStrokeCount - offset;

  startingStrokeId = source.GetStartindex() + offset;

  for (size_t i = 0; i < count; ++i) {
    const StenoStrokeHistoryEntry &entry = source[offset + i];
    strokes[i] = entry.stroke;
    states[i] = entry.state;
  }
  hasModifiedStrokeHistory = false;
}

void StenoSegmentBuilder::AddSegments(BuildSegmentContext &context,
                                      size_t &offset, size_t endOffset) {
  while (offset < endOffset) {
    if (DirectLookup(context, offset, endOffset)) {
      continue;
    }
    if (AutoSuffixLookup(context, offset, endOffset)) {
      continue;
    }

    AddRawStroke(context, offset);
  }
}

size_t
StenoSegmentBuilder::GetFirstDefinitionBoundaryLength(size_t offset,
                                                      size_t length) const {
  for (size_t i = 1; i < length; ++i) {
    if (states[offset + i].IsDefinitionStart()) {
      return i;
    }
  }
  return length;
}

bool StenoSegmentBuilder::DirectLookup(BuildSegmentContext &context,
                                       size_t &offset, size_t endOffset) {
  size_t startLength = endOffset - offset;
  if (startLength > context.maximumOutlineLength) {
    startLength =
        GetFirstDefinitionBoundaryLength(offset, context.maximumOutlineLength);
  }

  size_t length = startLength;
  while (length > 0) {
    StenoDictionaryLookupResult lookup =
        context.dictionary.Lookup(strokes + offset, length);

    if (!lookup.IsValid()) {
      if (hasModifiedStrokeHistory ||
          states[offset].lookupType == SegmentLookupType::HISTORY_MODIFIED) {
        --length;
      } else if (states[offset].ShouldStopProcessingLookupType(
                     SegmentLookupType::DIRECT)) {
        return false;
      } else {
        length = GetFirstDefinitionBoundaryLength(offset, length - 1);
      }
      continue;
    }

    const char *lookupText = lookup.GetText();

    if (lookupText[0] == '=') [[unlikely]] {
      if (Str::HasPrefix(lookupText, "=retro_transform:")) {
        if (context.segments.IsEmpty()) {
          context.segments.Add(
              StenoSegment(length, SegmentLookupType::DIRECT, states + offset,
                           StenoDictionaryLookupResult::CreateDynamicString(
                               EscapeCommand(lookupText))));
        } else {
          HandleRetroTransform(context, lookupText, offset, length);
        }
        offset += length;

        lookup.Destroy();
        return true;
      }
      if (Str::HasPrefix(lookupText, "=set_value:")) {
        if (context.segments.IsEmpty()) {
          context.segments.Add(
              StenoSegment(length, SegmentLookupType::DIRECT, states + offset,
                           StenoDictionaryLookupResult::CreateDynamicString(
                               EscapeCommand(lookupText))));
        } else {
          HandleRetroSetValue(context, lookupText, offset, length);
        }
        offset += length;

        lookup.Destroy();
        return true;
      }
      if (Str::HasPrefix(lookupText, "=transform:")) {
        const char *format = lookupText + sizeof("=transform:") - 1;
        BufferWriter writer;
        EscapeCommand(writer, lookupText);
        CreateTransformString(writer, context, format);
        context.segments.Add(StenoSegment(
            length, SegmentLookupType::DIRECT, states + offset,
            StenoDictionaryLookupResult::CreateFromBuffer(writer)));
        offset += length;

        lookup.Destroy();
        return true;
      }
      if (Str::Eq(lookupText, "=retro_toggle_asterisk")) {
        if (offset + length == count) {
          context.lastSegmentCommand = "=retro_toggle_asterisk";
        }
        goto HandleRetroToggleAsterisk;
      }
      if (Str::Eq(lookupText, "=retro_insert_space")) {
        if (offset + length == count) {
          context.lastSegmentCommand = "=retro_insert_space";
        }
        goto HandleRetroInsertSpace;
      }
      if (Str::Eq(lookupText, "=repeat_last_stroke")) {
        if (offset + length == count) {
          context.lastSegmentCommand = "=repeat_last_stroke";
        }
        goto HandleRepeatLastStroke;
      }
    }

    if (lookupText[0] == '{' && lookupText[1] == '*') [[unlikely]] {
      if (lookupText[2] == '?' && lookupText[3] == '}') { // {*?}
        if (offset + length == count) {
          context.lastSegmentCommand = "{*?}";
        }
      HandleRetroInsertSpace:
        lookup.Destroy();
        HandleRetroInsertSpace(context, offset, length);
        ReevaluateSegments(context, offset);
        return true;
      } else if (lookupText[2] == '}') { // {*}
        if (offset + length == count) {
          context.lastSegmentCommand = "{*}";
        }
      HandleRetroToggleAsterisk:
        lookup.Destroy();
        HandleRetroToggleAsterisk(context, offset, length);
        ReevaluateSegments(context, offset);
        return true;
      } else if (lookupText[2] == '+' && lookupText[3] == '}') { // {*+}
        if (offset + length == count) {
          context.lastSegmentCommand = "{*+}";
        }
      HandleRepeatLastStroke:
        lookup.Destroy();
        HandleRepeatLastStroke(context, offset, length);
        ReevaluateSegments(context, offset);
        return true;
      }
    }

    context.segments.Add(StenoSegment(length, SegmentLookupType::DIRECT,
                                      states + offset, lookup));
    offset += length;
    return true;
  }

  return false;
}

bool StenoSegmentBuilder::AutoSuffixLookup(BuildSegmentContext &context,
                                           size_t &offset, size_t endOffset) {

  // See which historical translations can be extended with auto-suffixes.
  const StenoState *oldestState =
      offset < context.maximumOutlineLength
          ? states
          : states + offset + 1 - context.maximumOutlineLength;

  size_t startingSegment = context.segments.GetCount();
  while (startingSegment > 0) {
    if (context.segments[startingSegment - 1].state < oldestState) {
      break;
    }

    // If a previous segment is not direct, then it would have already attempted
    // to autosuffix as long as possible, so doesn't need to be extended.
    if (context.segments[startingSegment - 1].lookupType !=
        SegmentLookupType::DIRECT) {
      break;
    }
    --startingSegment;
  }

  for (StenoSegment &existingSegment : context.segments.Skip(startingSegment)) {
    const StenoSegment segment =
        AutoSuffixTest(context, existingSegment, offset, endOffset);
    if (!segment.IsValid()) {
      continue;
    }

    // There's a match! Pop off history.
    offset = segment.GetEndStrokeIndex(states);
    StenoSegmentList &segments = context.segments;
    for (;;) {
      StenoSegment &back = segments.Back();
      back.lookup.Destroy();
      if (&back != &existingSegment) {
        segments.Pop();

        continue;
      }
      existingSegment = segment;
      return true;
    }
  }

  // No historical translations matched. Try auto suffixing at this offset.
  size_t startLength = endOffset - offset;
  if (startLength > context.maximumOutlineLength) {
    if (!hasModifiedStrokeHistory &&
        states[offset].lookupType != SegmentLookupType::HISTORY_MODIFIED &&
        states[offset].lookupType != SegmentLookupType::AUTO_SUFFIX) {
      return false;
    }
    startLength =
        GetFirstDefinitionBoundaryLength(offset, context.maximumOutlineLength);
  }
  const StenoSegment segment = AutoSuffixTest(context, offset, startLength, 1);

  if (!segment.IsValid()) {
    return false;
  }

  // Auto-suffix worked. Add it to the list.
  context.segments.Add(segment);
  offset += segment.strokeLength;
  return true;
}

StenoSegment StenoSegmentBuilder::AutoSuffixTest(BuildSegmentContext &context,
                                                 const StenoSegment &segment,
                                                 size_t offset,
                                                 size_t endOffset) {
  const size_t lastStrokeOffset = segment.GetStrokeIndex(states);
  size_t startLength = endOffset - lastStrokeOffset;
  if (startLength > context.maximumOutlineLength) {
    if (!hasModifiedStrokeHistory &&
        states[lastStrokeOffset].lookupType !=
            SegmentLookupType::HISTORY_MODIFIED &&
        states[lastStrokeOffset].lookupType != SegmentLookupType::AUTO_SUFFIX) {
      return StenoSegment::CreateInvalid();
    }
    startLength = GetFirstDefinitionBoundaryLength(
        lastStrokeOffset, context.maximumOutlineLength);
  }

  const size_t minimumLength = offset - lastStrokeOffset + 1;
  return AutoSuffixTest(context, lastStrokeOffset, startLength, minimumLength);
}

StenoSegment StenoSegmentBuilder::AutoSuffixTest(BuildSegmentContext &context,
                                                 size_t offset,
                                                 size_t startLength,
                                                 size_t minimumLength) {
  StenoStroke localStrokes[startLength];
  (strokes + offset)->CopyTo(localStrokes, startLength);

  const StenoOrthography &orthography = context.orthography.data;

  size_t length = startLength;
  while (length >= minimumLength) {
    const StenoStroke endStroke = strokes[offset + length - 1];
    if ((endStroke & orthography.autoSuffixMask).IsNotEmpty()) {
      for (const StenoOrthographyAutoSuffix &suffix :
           orthography.autoSuffixes) {
        if ((endStroke & suffix.stroke).IsEmpty()) {
          continue;
        }
        localStrokes[length - 1] = endStroke & ~suffix.stroke;

        StenoDictionaryLookupResult lookup =
            context.dictionary.Lookup(localStrokes, length);

        if (lookup.IsValid()) {
          const char *text = lookup.GetText();
          const char *result = Str::Join(text, suffix.text);
          lookup.Destroy();
          return StenoSegment(
              length, SegmentLookupType::AUTO_SUFFIX, states + offset,
              StenoDictionaryLookupResult::CreateDynamicString(result));
        }
      }
    }
    if (hasModifiedStrokeHistory ||
        states[offset].lookupType == SegmentLookupType::HISTORY_MODIFIED) {
      --length;
    } else if (states[offset].ShouldStopProcessingLookupType(
                   SegmentLookupType::AUTO_SUFFIX)) {
      break;
    } else {
      length = GetFirstDefinitionBoundaryLength(offset, length - 1);
    }
  }

  return StenoSegment::CreateInvalid();
}

void StenoSegmentBuilder::AddRawStroke(BuildSegmentContext &context,
                                       size_t &offset) {
  if (strokes[offset].IsEmpty()) {
    // The only time empty strokes are introduced are when there's
    // stroke buffer modifications. The NO_OP is used to extend the translation
    // buffer size.
    context.segments.Add(StenoSegment(1, SegmentLookupType::HISTORY_MODIFIED,
                                      states + offset,
                                      StenoDictionaryLookupResult::NO_OP));
  } else {
    hasRawStroke = true;

    char buffer[StenoStroke::MAX_STRING_LENGTH];
    char *end = strokes[offset].ToString(buffer);
    context.segments.Add(StenoSegment(
        1, SegmentLookupType::STROKE, states + offset,
        StenoDictionaryLookupResult::CreateDupN(buffer, end - buffer)));
  }

  ++offset;
}

void StenoSegmentBuilder::ReevaluateSegments(BuildSegmentContext &context,
                                             size_t &offset) {
  // Removes all segments that could be affected and updates offset to
  // reprocess them.
  const size_t currentOffset = offset;
  const size_t maximumOutlineLength = context.maximumOutlineLength;
  while (context.segments.IsNotEmpty()) {
    StenoSegment &lastSegment = context.segments.Back();
    const size_t lastOffset = lastSegment.GetStrokeIndex(states);
    if (lastOffset + maximumOutlineLength < currentOffset) {
      break;
    }

    lastSegment.lookup.Destroy();
    context.segments.Pop();
    offset = lastOffset;
  }

  // Reprocess them. Only process up to currentOffset here.
  const size_t reprocessOffset = offset;
  AddSegments(context, offset, currentOffset);

  // Ensure all elements after reprocessOffset are tagged with HISTORY_MODIFIED.
  for (size_t i = 0; i < context.segments.GetCount(); ++i) {
    StenoSegment *segment = &context.segments[i];
    const size_t segmentOffset = segment->GetStrokeIndex(states);
    if (segmentOffset < reprocessOffset) {
      continue;
    }

    segment->lookupType = SegmentLookupType::HISTORY_MODIFIED;
  }
}

struct RetroSetValueParameters {
  uint32_t index;
  uint32_t wordCount;
  const char *format;

  bool Parse(const char *command);
};

bool RetroSetValueParameters::Parse(const char *command) {
  const char *p = command + Str::ConstLength("=set_value:");
  p = Str::ParseInteger((int *)&index, p, false);
  if (!p || *p != ':') {
    return false;
  }

  p = Str::ParseInteger((int *)&wordCount, p + 1, false);
  if (!p || wordCount == 0) {
    return false;
  }
  format = p;
  return true;
}

void StenoSegmentBuilder::HandleRetroSetValue(BuildSegmentContext &context,
                                              const char *command,
                                              size_t currentOffset,
                                              size_t length) {
  // set_value:<value_index>:<count>
  // =set_value:0:1
  RetroSetValueParameters parameters;

  if (context.segments.GetCount() == 0 || !parameters.Parse(command)) {
    context.segments.Add(
        StenoSegment(length, SegmentLookupType::DIRECT, states + currentOffset,
                     StenoDictionaryLookupResult::CreateDynamicString(
                         EscapeCommand(command))));
    return;
  }

  const char *format = parameters.format;
  while (*format && *format == ' ') {
    ++format;
  }

  size_t startingSegmentIndex = context.segments.GetCount();
  for (size_t i = 0; i < parameters.wordCount && startingSegmentIndex; ++i) {
    startingSegmentIndex =
        context.segments.GetWordStartingSegmentIndex(startingSegmentIndex - 1);
  }

  // Only set the value if it is the last entry in the buffer.
  char *text = context.engine.ConvertText(
      context.segments, startingSegmentIndex, startingStrokeId);
  const size_t backspaceCount = Utf8::Length(text);
  if (currentOffset + length == count) {
    // Store for later update.
    free(context.setValueText);
    context.setValueIndex = parameters.index;
    context.setValueText = Str::Trim(text);
  }
  free(text);

  BufferWriter writer;
  EscapeCommand(writer, command);
  writer.WriteString("{^}");
  for (size_t i = 0; i < backspaceCount; ++i) {
    writer.WriteByte('\b');
  }

  const StenoState startingState =
      *context.segments[startingSegmentIndex].state;
  writer.Printf("{:set_case:%d:%d}", startingState.caseMode,
                startingState.overrideCaseMode);
  if (startingState.joinNext) {
    writer.WriteString("{^}");
  }

  // Special case if followed by =transform
  if (Str::HasPrefix(format, "=transform:")) {
    char *oldTemplate = nullptr;
    if (context.setValueText) {
      oldTemplate = context.engine.SwapTemplateValue(parameters.index,
                                                     context.setValueText);
    }
    CreateTransformString(writer, context,
                          format + Str::ConstLength("=transform:"));
    if (context.setValueText) {
      context.engine.SwapTemplateValue(parameters.index, oldTemplate);
    }
  } else {
    writer.WriteString(format);
  }

  context.segments.Add(
      StenoSegment(length, SegmentLookupType::DIRECT, states + currentOffset,
                   StenoDictionaryLookupResult::CreateFromBuffer(writer)));
}

void StenoSegmentBuilder::HandleRetroTransform(BuildSegmentContext &context,
                                               const char *command,
                                               size_t currentOffset,
                                               size_t length) {

  const char *format = command + Str::ConstLength("=retro_transform:");

  int count = 1;
  if (Ascii::IsDecimalDigit(*format)) {
    format = Str::ParseInteger(&count, format, false);
    if (format == nullptr || count == 0) {
      // Don't do anything.
      return;
    }
    if (*format == ':') {
      ++format;
    }
  }

  size_t startingSegmentIndex = context.segments.GetCount();
  for (size_t i = 0; i < count && startingSegmentIndex; ++i) {
    startingSegmentIndex =
        context.segments.GetWordStartingSegmentIndex(startingSegmentIndex - 1);
  }

  BufferWriter bufferWriter;
  EscapeCommand(bufferWriter, command);
  WriteRetroTransform(context.segments, startingSegmentIndex, format,
                      bufferWriter);

  StenoSegment &startingSegment = context.segments[startingSegmentIndex];
  const size_t startingStrokeOffset = startingSegment.GetStrokeIndex(states);
  context.SetSegmentCount(startingSegmentIndex);

  context.segments.Add(StenoSegment(
      currentOffset + length - startingStrokeOffset,
      SegmentLookupType::HISTORY_MODIFIED, states + startingStrokeOffset,
      StenoDictionaryLookupResult::CreateFromBuffer(bufferWriter)));
}

void StenoSegmentBuilder::WriteRetroTransform(const StenoSegmentList &segments,
                                              size_t startingSegmentIndex,
                                              const char *format,
                                              BufferWriter &output) const {

  const size_t strokeCount =
      segments.Back().GetEndStenoState() - segments[startingSegmentIndex].state;

  for (;;) {
    switch (char c = *format++; c) {
    case '\0':
      return;
    case '%':
      c = *format++;
      switch (c) {
      case '\0':
        return;
      case 'd':
      case 'l':
        for (size_t i = startingSegmentIndex; i < segments.GetCount(); ++i) {
          if (i != startingSegmentIndex) {
            output.WriteByte(' ');
          }
          const char *text = segments[i].lookup.GetText();
          // Need to escape any special characters.
          while (*text) {
            switch (*text) {
            case '{':
            case ' ':
            case '\\':
              output.WriteByte('\\');
              [[fallthrough]];
            default:
              output.WriteByte(*text++);
            }
          }
        }
        break;
      case 'o':
      case 's': {
        char buffer[StenoStroke::MAX_STRING_LENGTH];
        const StenoStroke *strokes =
            this->strokes +
            segments[startingSegmentIndex].GetStrokeIndex(states);

        for (size_t i = 0; i < strokeCount; ++i) {
          if (i != 0) {
            output.WriteByte('/');
          }
          char *bufferEnd = strokes[i].ToString(buffer);
          output.Write(buffer, bufferEnd - buffer);
        }
      } break;
      case 't':
        output.Write("{^}", 3);
        for (size_t i = startingSegmentIndex; i < segments.GetCount(); ++i) {
          output.WriteByte(' ');
          const char *text = segments[i].lookup.GetText();
          output.WriteString(text);
        }
        output.Write("{^}", 3);
        break;
      case '%':
        output.WriteByte('%');
        break;
      default:
        output.WriteByte('%');
        output.WriteByte(c);
        break;
      }
      break;
    default:
      output.WriteByte(c);
      break;
    }
  }
}

void StenoSegmentBuilder::CreateTransformString(BufferWriter &bufferWriter,
                                                BuildSegmentContext &context,
                                                const char *format) const {

  enum class Formatter {
    NORMAL,
    UPPER,
    LOWER,
    TITLE,
    CAPITALIZE,
  };

  Formatter formatter;
  Utf8Pointer p(format);

  for (;;) {
    switch (int c = *p++; c) {
    case '\0':
      return;

    case '%':
      c = *p++;
      formatter = Formatter::NORMAL;

      switch (c) {
      case '\0':
        return;
      case 'u':
        formatter = Formatter::UPPER;
        c = *p++;
        break;
      case 'l':
        formatter = Formatter::LOWER;
        c = *p++;
        break;
      case 't':
        formatter = Formatter::TITLE;
        c = *p++;
        break;
      case 'c':
        formatter = Formatter::CAPITALIZE;
        c = *p++;
        break;
      }

      switch (c) {
      case '\0':
        return;
      case '%':
        bufferWriter.WriteByte('%');
        break;
      case '0' ... '9': {
        size_t index = c - '0';
        while (Ascii::IsDecimalDigit(*p)) {
          index = index * 10 + *p++ - '0';
        }

        Utf8Pointer value(context.engine.GetTemplateValue(index));

        bool isStart = true;
        while (*value) {
          uint32_t c = *value++;

          switch (formatter) {
          case Formatter::NORMAL:
            // Do nothing
            break;
          case Formatter::UPPER:
            c = Unicode::ToUpper(c);
            break;
          case Formatter::LOWER:
            c = Unicode::ToLower(c);
            break;
          case Formatter::TITLE:
            if (Ascii::IsWhitespace(c)) {
              isStart = true;
            } else if (isStart) {
              c = Unicode::ToUpper(c);
              isStart = false;
            }
            break;
          case Formatter::CAPITALIZE:
            if (!Ascii::IsWhitespace(c) && isStart) {
              c = Unicode::ToUpper(c);
              isStart = false;
            }
            break;
          }

          if (c < 128) {
            switch (c) {
            case ' ':
            case '\\':
            case '{':
              bufferWriter.WriteByte('\\');
              [[fallthrough]];

            default:
              bufferWriter.WriteByte(c);
              break;
            }
          } else {
            bufferWriter.WriteUtf8(c);
          }
        }
      } break;
      default:
        bufferWriter.WriteByte('%');
        bufferWriter.WriteUtf8(c);
        break;
      }
      break;

    default:
      bufferWriter.WriteUtf8(c);
      break;
    }
  }
}

char *StenoSegmentBuilder::EscapeCommand(const char *p) {
  BufferWriter writer;
  EscapeCommand(writer, p);
  return writer.TerminateStringAndAdoptBuffer();
}

void StenoSegmentBuilder::EscapeCommand(BufferWriter &writer, const char *p) {
  writer.WriteByte('{');
  writer.WriteByte(':');
  writer.WriteByte('=');
  while (*p) {
    const int c = *p++;
    switch (c) {
    case '{':
    case '}':
    case ':':
    case '\\':
      writer.WriteByte('\\');
      [[fallthrough]];
    default:
      writer.WriteByte(c);
      break;
    }
  }
  writer.WriteByte('}');
}

void StenoSegmentBuilder::UpdateLastSegmentWithCommand(
    BuildSegmentContext &context, const char *command) {
  if (context.segments.IsEmpty()) {
    return;
  }

  StenoSegment &back = context.segments.Back();
  BufferWriter writer;
  EscapeCommand(writer, command);
  const char *text = back.lookup.GetText();
  writer.WriteString(text);
  back.lookup.Destroy();
  back.lookup = StenoDictionaryLookupResult::CreateFromBuffer(writer);
}

void StenoSegmentBuilder::ResetStrokes(size_t offset, size_t length) {
  StenoState emptyState;
  emptyState.Reset();

  for (size_t i = 0; i < length; ++i) {
    strokes[offset + i] = StenoStroke(0);
    states[offset + i] = emptyState;
  }
}

void StenoSegmentBuilder::HandleRetroInsertSpace(BuildSegmentContext &context,
                                                 size_t currentOffset,
                                                 size_t length) {
  hasModifiedStrokeHistory = true;

  if (currentOffset == 0) {
    ResetStrokes(currentOffset, length);
    return;
  }

  const StenoStroke lastStroke = strokes[currentOffset - 1];
  const StenoState lastState = states[currentOffset - 1];

  ResetStrokes(currentOffset - 1, length);

  strokes[currentOffset + length - 1] = lastStroke;
  states[currentOffset + length - 1] = lastState;
}

void StenoSegmentBuilder::HandleRetroToggleAsterisk(
    BuildSegmentContext &context, size_t currentOffset, size_t length) {
  hasModifiedStrokeHistory = true;

  ResetStrokes(currentOffset, length);

  while (currentOffset != 0) {
    --currentOffset;
    if (strokes[currentOffset].IsNotEmpty()) {
      strokes[currentOffset] ^= StrokeMask::STAR;
      return;
    }
  }
}

void StenoSegmentBuilder::HandleRepeatLastStroke(BuildSegmentContext &context,
                                                 size_t currentOffset,
                                                 size_t length) {
  hasModifiedStrokeHistory = true;

  if (currentOffset == 0) {
    ResetStrokes(currentOffset, length);
    return;
  }

  const StenoStroke lastStroke = strokes[currentOffset - 1];
  const StenoState state = states[currentOffset];

  ResetStrokes(currentOffset, length - 1);

  strokes[currentOffset + length - 1] = lastStroke;
  states[currentOffset + length - 1] = state;
}

//---------------------------------------------------------------------------
//---------------------------------------------------------------------------

#include "dictionary/compact_map_dictionary.h"
#include "dictionary/debug_dictionary.h"
#include "dictionary/dictionary_list.h"
#include "dictionary/emily_symbols_dictionary.h"
#include "dictionary/test_dictionary.h"
#include "engine.h"
#include "orthography.h"
#include "str.h"
#include "system.h"
#include "unit_test.h"

TEST_BEGIN("StrokeHistory: Test single segment") {
  StenoCompactMapDictionary *mainDictionary = new (TestDictionary::definition)
      StenoCompactMapDictionary(TestDictionary::definition);
  StenoDictionary *const DICTIONARIES[] = {
      &StenoEmilySymbolsDictionary::specifySpacesInstance,
      mainDictionary,
  };
  StenoDictionaryList dictionary(DICTIONARIES, 2);

  StenoSegmentBuilder history;
  // spellchecker: disable
  history.Add(StenoStroke("TEFT"), StenoState());
  // spellchecker: enable

  StenoSegmentList segments(16);
  StenoSystem system;
  const StenoCompiledOrthography orthography(
      StenoOrthography::emptyOrthography);

  StenoEngine engine(dictionary, &system, orthography);
  BuildSegmentContext context(segments, engine);
  history.CreateSegments(context);

  assert(segments.GetCount() == 1);
  assert(Str::Eq(segments[0].lookup.GetText(), "test"));

  delete mainDictionary;
}
TEST_END

TEST_BEGIN("StrokeHistory: Test two segments, with multi-stroke") {
  StenoCompactMapDictionary *mainDictionary = new (TestDictionary::definition)
      StenoCompactMapDictionary(TestDictionary::definition);
  StenoDictionary *const DICTIONARIES[] = {
      &StenoEmilySymbolsDictionary::specifySpacesInstance,
      mainDictionary,
  };
  StenoDictionaryList dictionary(DICTIONARIES, 2);

  StenoSegmentBuilder history;
  // spellchecker: disable
  history.Add(StenoStroke("TEFT"), StenoState{});
  history.Add(StenoStroke("TEFT"), StenoState{});
  history.Add(StenoStroke("-D"), StenoState{});
  // spellchecker: enable

  StenoSegmentList segments(16);
  StenoSystem system;
  const StenoCompiledOrthography orthography(
      StenoOrthography::emptyOrthography);

  StenoEngine engine(dictionary, &system, orthography);
  BuildSegmentContext context(segments, engine);
  history.CreateSegments(context);

  assert(segments.GetCount() == 2);
  assert(Str::Eq(segments[0].lookup.GetText(), "test"));
  assert(Str::Eq(segments[1].lookup.GetText(), "tested"));

  delete mainDictionary;
}
TEST_END

TEST_BEGIN("StrokeHistory: Test *? splits strokes") {
  StenoCompactMapDictionary *mainDictionary = new (TestDictionary::definition)
      StenoCompactMapDictionary(TestDictionary::definition);
  StenoDictionary *const DICTIONARIES[] = {
      &StenoEmilySymbolsDictionary::specifySpacesInstance,
      mainDictionary,
  };
  StenoDictionaryList dictionary(DICTIONARIES, 2);

  StenoSegmentBuilder history;
  // spellchecker: disable
  history.Add(StenoStroke("TEFT"), StenoState{});
  history.Add(StenoStroke("-D"), StenoState{});
  history.Add(StenoStroke("SKWHU"), StenoState{});
  // spellchecker: enable

  StenoSegmentList segments(16);
  StenoSystem system;
  const StenoCompiledOrthography orthography(
      StenoOrthography::emptyOrthography);

  StenoEngine engine(dictionary, &system, orthography);
  BuildSegmentContext context(segments, engine);
  history.CreateSegments(context);

  assert(segments.GetCount() == 3);
  assert(Str::Eq(segments[0].lookup.GetText(), "test"));
  assert(Str::Eq(segments[1].lookup.GetText(), "{:=}"));
  assert(Str::Eq(segments[2].lookup.GetText(), "{:=\\{*?\\}}-D"));

  delete mainDictionary;
}
TEST_END

TEST_BEGIN("StrokeHistory: Test * toggles lookup") {
  StenoDebugDictionary dictionary;
  dictionary.SetResponse("{*}");

  StenoSegmentBuilder history;
  // spellchecker: disable
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("#EU"), StenoState());
  // spellchecker: enable

  StenoSegmentList segments(16);
  StenoSystem system;
  const StenoCompiledOrthography orthography(
      StenoOrthography::emptyOrthography);

  StenoEngine engine(dictionary, &system, orthography);
  BuildSegmentContext context(segments, engine);
  history.CreateSegments(context);

  assert(segments.GetCount() == 2);
  assert(Str::Eq(segments[0].lookup.GetText(), "T*EFT"));
  assert(Str::Eq(segments[1].lookup.GetText(), "{:=\\{*\\}}{:=}"));
}
TEST_END

TEST_BEGIN("StrokeHistory: Test {*?} behaves properly") {
  StenoSegmentBuilder history;
  // spellchecker: disable
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("SKWH-U"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  history.Add(StenoStroke("TEFT"), StenoState());
  // spellchecker: enable

  StenoSegmentList segments(16);
  StenoSystem system;
  const StenoCompiledOrthography orthography(
      StenoOrthography::emptyOrthography);

  StenoCompactMapDictionary *mainDictionary = new (TestDictionary::definition)
      StenoCompactMapDictionary(TestDictionary::definition);
  StenoDictionary *const DICTIONARIES[] = {
      &StenoEmilySymbolsDictionary::specifySpacesInstance,
      mainDictionary,
  };
  StenoDictionaryList dictionary(DICTIONARIES, 2);
  StenoEngine engine(dictionary, &system, orthography);
  BuildSegmentContext context(segments, engine);
  history.CreateSegments(context);

  assert(segments.GetCount() == 10);
  assert(Str::Eq(segments[0].lookup.GetText(), "test"));
  assert(Str::Eq(segments[1].lookup.GetText(), "{:=}"));
  assert(Str::Eq(segments[2].lookup.GetText(), "test"));
  assert(Str::Eq(segments[3].lookup.GetText(), "test"));
  assert(Str::Eq(segments[4].lookup.GetText(), "test"));
  assert(Str::Eq(segments[5].lookup.GetText(), "test"));
  assert(Str::Eq(segments[6].lookup.GetText(), "test"));
  assert(Str::Eq(segments[7].lookup.GetText(), "test"));
  assert(Str::Eq(segments[8].lookup.GetText(), "test"));
  assert(Str::Eq(segments[9].lookup.GetText(), "test"));

  delete mainDictionary;
}
TEST_END

//---------------------------------------------------------------------------
