//---------------------------------------------------------------------------

#pragma once
#include "orthography.h"
#include "processor/processor.h"
#include "segment_builder.h"
#include "static_allocate.h"
#include "steno_key_code_buffer.h"
#include "steno_key_code_emitter.h"
#include "stroke_history.h"

//---------------------------------------------------------------------------

class Console;
class Pattern;
class StenoDictionary;
class StenoReverseDictionaryLookup;
class StenoSegmentList;
class StenoUserDictionary;

struct StenoSystem;

//---------------------------------------------------------------------------

class StenoEngine final : public StenoProcessorElement {
public:
  StenoEngine(StenoDictionary &dictionary, const StenoSystem *system,
              const StenoCompiledOrthography &orthography,
              StenoStroke undoStroke = StenoStroke(StrokeMask::STAR),
              StenoUserDictionary *userDictionary = nullptr);

  size_t GetStrokeCount() const { return strokeCount; }

  void Process(const StenoKeyState &value, StenoAction action);
  void Process(StenoStroke stroke);
  void ProcessUndo();
  void ProcessStroke(StenoStroke stroke);
  bool ProcessScanCode(uint32_t scanCodeAndModifiers, ScanCodeAction action);

  void SendText(const uint8_t *p);
  void PrintInfo() const;
  void PrintDictionary(const char *name) const;

  void ListDictionaries() const;
  bool EnableDictionary(const char *name);
  bool DisableDictionary(const char *name);
  bool ToggleDictionary(const char *name);
  void EnableAllDictionaries();
  void DisableAllDictionaries();

  void ReverseLookup(StenoReverseDictionaryLookup &lookup) const;

  StenoDictionary &GetDictionary() const { return *activeDictionary; }
  const StenoCompiledOrthography &GetOrthography() const { return orthography; }

  void SetErrorDictionary(StenoDictionary *dictionary) {
    activeDictionary = dictionary;
  }
  void ClearErrorDictionary() { activeDictionary = storedDictionaries; }

  bool IsSpaceAfter() const { return placeSpaceAfter; }
  void SetSpaceAfter(bool spaceAfter) { placeSpaceAfter = spaceAfter; }

  bool IsJoinNext() const { return state.joinNext; }

  void AddConsoleCommands(Console &console);

  static JavelinStaticAllocate<StenoEngine> container;
  static StenoEngine &GetInstance() { return container.value; }

  const char *GetTemplateValue(size_t index) const {
    if (index >= TEMPLATE_VALUE_COUNT)
      return "";
    return templateValues[index].GetValue();
  }

  // data needs to be dynamically allocated, and StenoEngine will assume
  // responsibility for its lifecycle.
  void SetTemplateValue(size_t index, char *data);

  char *SwapTemplateValue(size_t index, char *data);

  char *ConvertText(StenoSegmentList &segments, size_t startingOffset,
                    size_t startingStrokeId);

  static void PrintSpacePosition_Binding();
  static void PrintStrokeCount_Binding();

private:
  static constexpr size_t PAPER_TAPE_SUGGESTION_SEGMENT_LIMIT = 8;

  StenoStroke undoStroke;
  bool placeSpaceAfter = false;
  StenoEngineMode mode = StenoEngineMode::NORMAL;

  size_t strokeCount = 0;

  // When error messages need to be displayed, activeDictionary is redirected
  // to an InvalidDictionary.
  StenoDictionary *activeDictionary;
  StenoDictionary *storedDictionaries;

  const StenoSystem *system;
  const StenoCompiledOrthography &orthography;
  StenoUserDictionary *const userDictionary;

  StenoState state;
  StenoState altTranslationState;
  char *addTranslationText = nullptr;

  StenoKeyCodeEmitter emitter;

  StenoStrokeHistory history;
  StenoStrokeHistory altTranslationHistory;

  struct ConversionBuffer {
    StenoSegmentBuilder segmentBuilder;
    StenoKeyCodeBuffer keyCodeBuffer;

    void Prepare(const StenoCompiledOrthography *orthography,
                 StenoDictionary *dictionary) {
      keyCodeBuffer.Prepare(orthography, dictionary);
    }
  };

  ConversionBuffer previousConversionBuffer;
  ConversionBuffer nextConversionBuffer;

  static constexpr size_t TEMPLATE_VALUE_COUNT = 64;
  struct TemplateValue {
    char *value;

    const char *GetValue() const { return value ? value : ""; }

    void Set(char *newValue);
    bool Set(size_t updateId, char *newValue);
  };
  TemplateValue templateValues[TEMPLATE_VALUE_COUNT] = {};

  struct ConvertTextData;

  void ProcessNormalModeUndo();
  void ProcessNormalModeStroke(StenoStroke stroke);

  void InitiateAddTranslationMode(const char *text);
  void ProcessAddTranslationModeUndo();
  void ProcessAddTranslationModeStroke(StenoStroke stroke);
  bool HandleAddTranslationModeScanCode(uint32_t scanCodeAndModifiers,
                                        ScanCodeAction action);
  void UpdateAddTranslationModeTextBuffer(ConversionBuffer &buffer);
  void EndAddTranslationMode();
  void FreeAddTranslationText();

  void InitiateAltMode(StenoEngineMode mode);
  void ProcessAltModeUndo();
  void ProcessAltModeStroke(StenoStroke stroke);
  bool HandleAltModeScanCode(uint32_t scanCodeAndModifiers,
                             ScanCodeAction action);
  void UpdateAltModeTextBuffer(ConversionBuffer &buffer);
  void EndAltMode();

  void ConsoleModeExecute();
  void LookupModeExecute();

  bool IsNewline(StenoStroke stroke) const;
  void AddTranslation(size_t newlineIndex);
  void DeleteTranslation(size_t newlineIndex);
  void ResetState();
  static void Pump();

  void CreateSegments(StenoSegmentList &segments, StenoSegmentBuilder &builder,
                      const StenoStroke *strokes, size_t length);

  void CreateSegments(BuildSegmentContext &context, size_t sourceStrokeCount,
                      ConversionBuffer &buffer, size_t conversionLimit,
                      StenoSegmentList &segments);
  void CreateSegmentsUsingLongerResult(BuildSegmentContext &context,
                                       size_t sourceStrokeCount,
                                       ConversionBuffer &buffer,
                                       size_t conversionLimit,
                                       StenoSegmentList &segments,
                                       const ConversionBuffer &longerBuffer,
                                       const StenoSegmentList &longerSegments);
  void ConvertText(StenoKeyCodeBuffer &keyCodeBuffer,
                   const StenoSegmentList &segments, size_t startingOffset,
                   size_t startingStrokeId, bool executeSideEffects,
                   bool placeSpaceAfter);

  void ConvertText(StenoKeyCodeBuffer &keyCodeBuffer,
                   const StenoSegmentList &segments, size_t startingOffset,
                   size_t startingStrokeId, bool executeSideEffects) {
    ConvertText(keyCodeBuffer, segments, startingOffset, startingStrokeId,
                executeSideEffects, placeSpaceAfter);
  }

  void DumpKeyCodeBufferElements() const;

  void PrintPaperTape(StenoStroke stroke,
                      const StenoSegmentList &previousSegments,
                      const StenoSegmentList &nextSegments) const;
  void PrintPaperTapeUndo(size_t undoCount) const;
  void PrintSuggestions(const StenoSegmentList &nextSegments,
                        size_t nextStartStrokeId);
  void PrintFingerSpellingSuggestions(const StenoSegmentList &nextSegments);
  void PrintSuggestion(const char *p, size_t arrowPrefixCount,
                       size_t strokeThreshold) const;
  char *PrintSegmentSuggestion(size_t startSegmentIndex, size_t startStrokeId,
                               size_t strokeThresholdCount,
                               const StenoSegmentList &segments,
                               char *lastLookup);
  void PrintTextLog(const StenoKeyCodeBuffer &previousKeyCodeBus,
                    const StenoKeyCodeBuffer &nextKeyCodeBuffer) const;

  size_t GetStartingStrokeForNormalModeProcessing() const;
  size_t GetStartingStrokeForNormalModeUndoProcessing(size_t undoCount) const;

  static void SetSpacePosition_Binding(void *context, const char *commandLine);
  static void ListDictionaries_Binding(void *context, const char *commandLine);
  static void EnableDictionary_Binding(void *context, const char *commandLine);
  static void DisableDictionary_Binding(void *context, const char *commandLine);
  static void ToggleDictionary_Binding(void *context, const char *commandLine);
  static void PrintDictionary_Binding(void *context, const char *commandLine);
  static void Lookup_Binding(void *context, const char *commandLine);
  static void LookupPrefix_Binding(void *context, const char *commandLine);
  static void LookupStroke_Binding(void *context, const char *commandLine);
  static void LookupPartialOutline_Binding(void *context,
                                           const char *commandLine);
  static void RemoveOutline_Binding(void *context, const char *commandLine);
  static void ProcessStrokes_Binding(void *context, const char *commandLine);

  static void ListTemplateValues_Binding(void *context,
                                         const char *commandLine);
  static void SetTemplateValue_Binding(void *context, const char *commandLine);

  friend class StenoEngineTester;
};

//---------------------------------------------------------------------------
