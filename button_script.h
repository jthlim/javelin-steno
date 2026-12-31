//---------------------------------------------------------------------------

#pragma once
#include "bit_field.h"
#include "button_state.h"
#include "container/static_list.h"
#include "scan_code_action.h"
#include "script.h"
#include "steno_key_state.h"
#include "writer.h"
#include <stddef.h>
#include <stdint.h>

//---------------------------------------------------------------------------

enum class ButtonScriptId : uint32_t {
  DISPLAY_OVERLAY,
  BATTERY_UPDATE,
  CONNECTION_UPDATE,
  PAIR_CONNECTION_UPDATE,
  KEYBOARD_LED_STATUS_UPDATE,
  BLE_ADVERTISING_UPDATE,
  BLE_SCANNING_UPDATE,
  U2F_STATUS_UPDATE,
  U2F_WINK,
  STENO_MODE_UPDATE,
  BLE_PAIR_COMPLETE,
  SET_LAYER,

  USER1,
  USER2,
  USER3,
  USER4,
  USER5,
  USER6,
  USER7,

  CONSOLE_ACCESS_REQUESTED,
  FLASH_WRITE_ACCESS_REQUESTED,

  BEACON_MODE_STARTED,
  LOCATION_ADVERTISING_UPDATE,
  RTC_UPDATE,

  REPORT_RECEIVED,  // Dongle only. Parameters: interface, report, data, length
  SCRIPT_EVENT,     // Dongle only. Parameters: eventString
  PAPER_TAPE_EVENT, // Parameters: outline, definition, undoCount

  COUNT,
};

//---------------------------------------------------------------------------

class ButtonScript : public Script {
public:
  ButtonScript(const uint8_t *byteCode);

  void ExecuteInitScript(uint32_t scriptTime) {
    isInInit = true;
    ExecuteScriptIndex(0, scriptTime);
    isInInit = false;
  }
  void ExecuteTickScript(uint32_t scriptTime) {
    ExecuteScriptIndex(1, scriptTime);
  }
  void ExecuteScriptIndex(size_t index, uint32_t scriptTime);
  void ExecuteScriptIndex(size_t index, uint32_t scriptTime,
                          const intptr_t *parameters, size_t parameterCount);
  void ExecuteScriptOffset(size_t offset) { Script::ExecuteScript(offset); }
  void ExecuteScriptOffset(size_t offset, uint32_t scriptTime);
  void ExecuteScriptCallback(const ScriptByteCode *byteCode, size_t offset,
                             uint32_t scriptTime);

  bool HasScript(ButtonScriptId scriptId) const {
    return scriptId < ButtonScriptId::COUNT &&
           scriptCallbacks[(size_t)scriptId].offset != 0;
  }
  void ExecuteScriptId(ButtonScriptId scriptId, uint32_t scriptTime);
  void ExecuteScriptId(ButtonScriptId scriptId, uint32_t scriptTime,
                       const intptr_t *parameters, size_t parameterCount);

  void PressButton(size_t keyIndex, uint32_t scriptTime) {
    ++pressCount;
    buttonState.Set(keyIndex);
    CallPress(keyIndex, scriptTime);
  }

  void UpdateAllPressButtonState(const ButtonState &pressed) {
    buttonState |= pressed;
  }
  void UpdateAllReleasedButtonState(const ButtonState &released) {
    buttonState &= ~released;
  }

  void ReleaseButton(size_t keyIndex, uint32_t scriptTime) {
    ++releaseCount;
    buttonState.Clear(keyIndex);
    CallRelease(keyIndex, scriptTime);
  }

  uint32_t GetModifiers() const {
    return (uint32_t)keyState.GetRange(0xe0, 0xe8);
  }

  void PrintInfo() const;

  bool IsTickScriptEmpty() const { return IsScriptIndexEmpty(1); }

  static bool IsWaitingForUserPresence();
  static void ReplyUserPresence(bool present);
  static const char *GetRelyingPartyId();
  static int GetSignatureAlgorithm();
  static void SetSignatureAlgorithms(const uint8_t *algorithms);

  static bool IsLocationAdvertising();

  void PrintEventHistory();

  void Reset();
  void SetReinit(bool value) { isInReinit = value; }

  static void RemoveScriptTimers();
  void CancelAllScriptsForByteCode(const ScriptByteCode *byteCode,
                                   size_t byteCodeSize);

  void SetScriptTime(uint32_t scriptTime) { this->scriptTime = scriptTime; }

  // Helpers.
  static size_t GetPressScriptIndex(size_t buttonIndex) {
    return 2 * buttonIndex + 2;
  }

  static size_t GetReleaseScriptIndex(size_t buttonIndex) {
    return 2 * buttonIndex + 3;
  }

  static size_t GetAnalogInputScriptIndex(size_t buttonCount,
                                          size_t analogValueIndex) {
    return GetPressScriptIndex(buttonCount) + analogValueIndex;
  }

  static size_t GetEncoderScriptIndex(size_t buttonCount,
                                      size_t analogValueCount,
                                      size_t encoderIndex) {
    return GetAnalogInputScriptIndex(buttonCount, analogValueCount) +
           encoderIndex;
  }

  static size_t GetPointerScriptIndex(size_t buttonCount,
                                      size_t analogValueCount,
                                      size_t encoderCount,
                                      size_t pointerScriptIndex) {
    return GetEncoderScriptIndex(buttonCount, analogValueCount, encoderCount) +
           pointerScriptIndex;
  }

  class TestHelper;

private:
  class Function;
  class TimerContext;
  class NullTimerContext;

  static constexpr size_t EVENT_HISTORY_COUNT = 4;
  static void (*const FUNCTION_TABLE[])(ButtonScript &, const ScriptByteCode *);

  struct ScriptCallback {
    const ScriptByteCode *byteCode;
    size_t offset;

    void Set(const ScriptByteCode *byteCode, size_t offset) {
      this->byteCode = byteCode;
      this->offset = offset;
    }
  };

  struct Buffer {
    Buffer *next;
    uint8_t data[0];
  };

  bool isInInit;
  bool isInReinit;
  bool isScriptRgbEnabled = true;
  uint8_t inPressAllCount;
  uint8_t inReleaseAllCount;
  uint8_t formatStringWriterIndex;
  uint32_t pressCount;
  uint32_t releaseCount;
  uint32_t scriptTime;
  StenoKeyState stenoState;
  char *eventHistory[EVENT_HISTORY_COUNT];
  ScriptCallback scriptCallbacks[(size_t)ButtonScriptId::COUNT];
  ButtonState buttonState;
  BitField<256> keyState;
  BitField<sizeof(size_t) * 8> mouseButtonState;
  StaticList<uint32_t, 8> otherScanCodes;
  LimitedBufferWriter formatStringWriter[2];
  LimitedBufferWriter consoleWriter;
  Buffer *bufferHead = nullptr;

  void ExecuteScript(size_t offset, uint32_t scriptTime);

  bool IsScriptEmpty(size_t offset) const;

  void StartTimer(int32_t timerId, uint32_t interval, bool isRepeating,
                  size_t offset, const ScriptByteCode *byteCode);
  void StopTimer(int32_t timerId);

  friend class ScriptTestHelper;

  void OnStenoKeyPressed();
  void OnStenoKeyReleased();
  void CancelStenoKeys(StenoKeyState state);
  void CancelAllStenoKeys();
  bool ProcessScanCode(uint32_t scanCode, ScanCodeAction action);
  bool DefaultIsScanCodePressed(uint32_t scanCode);
  bool IsScanCodePressed(uint32_t scanCode);
  void ReleaseAll();

  void SendText(const uint8_t *text);
  void RunConsoleCommand(const char *command, const ScriptByteCode *byteCode);

  void SetScript(ButtonScriptId scriptId, const ScriptByteCode *byteCode,
                 size_t offset) {
    if (scriptId < ButtonScriptId::COUNT) {
      scriptCallbacks[(size_t)scriptId].Set(byteCode, offset);
    }
  }

  void CallPress(size_t keyIndex, uint32_t scriptTime) {
    ExecuteScriptIndex(GetPressScriptIndex(keyIndex), scriptTime);
  }
  void CallRelease(size_t keyIndex, uint32_t scriptTime) {
    ExecuteScriptIndex(GetReleaseScriptIndex(keyIndex), scriptTime);
  }

  void
  CancelAllCallbacksForByteCode(const Interval<const uint8_t *> &byteCodeRange);
  void
  CancelAllTimersForByteCode(const Interval<const uint8_t *> &byteCodeRange);
  void
  CancelAllCombosForByteCode(const Interval<const uint8_t *> &byteCodeRange);

  LimitedBufferWriter &GetStringWriter() {
    LimitedBufferWriter &writer = formatStringWriter[formatStringWriterIndex];
    formatStringWriterIndex = (formatStringWriterIndex + 1) & 1;
    return writer;
  }
};

//---------------------------------------------------------------------------
