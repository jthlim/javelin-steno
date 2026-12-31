//---------------------------------------------------------------------------

#include "button_script_manager.h"
#include "ascii.h"
#include "base64.h"
#include "clock.h"
#include "console.h"
#include "flash.h"
#include "str.h"
#include "timer_manager.h"

//---------------------------------------------------------------------------

#define CONSOLE_LOG_BUTTON_PRESSES 0
#define PROFILE_BUTTON_ACTIVITY 0

//---------------------------------------------------------------------------

constexpr intptr_t COMBO_TIMER_ID = -(('C' << 16) | ('T' << 8) | 'I');

//--------------------------------------------------------------------

JavelinStaticAllocate<ButtonScriptManager> ButtonScriptManager::container;

//---------------------------------------------------------------------------

ButtonState PendingComboButtons::CreateButtonState(size_t count) const {
  ButtonState state = {};
  for (size_t i = 0; i < count; ++i) {
    state.Set((*this)[i].buttonIndex);
  }
  return state;
}

void Combo::Set(bool isOrdered, int comboTimeOut, const uint8_t *buttonList,
                const ScriptByteCode *byteCode, size_t pressScriptOffset,
                size_t releaseScriptOffset) {
  this->isOrdered = isOrdered;
  this->isPressed = false;
  this->isReleased = true;
  this->comboTimeOut = comboTimeOut;
  this->byteCode = byteCode;
  this->pressScriptOffset = pressScriptOffset;
  this->releaseScriptOffset = releaseScriptOffset;
  this->buttonList = buttonList;
  buttonState.ClearAll();
  for (;;) {
    const size_t buttonIndex = *buttonList++;
    if (buttonIndex == 0xff) {
      break;
    }
    if (buttonIndex < buttonState.GetCount()) {
      buttonState.Set(buttonIndex);
    }
  }
}

ComboMatch Combo::Match(const PendingComboButtons &buttons, size_t buttonCount,
                        const ButtonState &state) const {
  if ((state & ~this->buttonState).IsAnySet()) {
    return ComboMatch::NO_MATCH;
  }

  if (state != this->buttonState) {
    if (!isOrdered) {
      return ComboMatch::PARTIAL_MATCH;
    }

    for (size_t i = 0; i < buttonCount; ++i) {
      if (buttonList[i] != buttons[i].buttonIndex) {
        return ComboMatch::NO_MATCH;
      }
    }
    return ComboMatch::PARTIAL_MATCH;
  }

  // At this point on, state bits match.
  if (!isOrdered) {
    return ComboMatch::FULL_MATCH;
  }

  for (size_t i = 0; i < buttonCount; ++i) {
    if (buttonList[i] != buttons[i].buttonIndex) {
      return ComboMatch::NO_MATCH;
    }
  }
  return ComboMatch::FULL_MATCH;
}

//---------------------------------------------------------------------------

ButtonScriptManager::ButtonScriptManager(const uint8_t *scriptByteCode)
    : script(scriptByteCode) {
  isScriptValid = script.IsValid();
  // At this point, Flash is never updating.
  shouldExecuteScripts = isScriptValid;
  hasTickScript = isScriptValid && HasTickScript();
  if (shouldExecuteScripts) {
    script.ExecuteInitScript(Clock::GetMilliseconds());
  }
}

void ButtonScriptManager::UpdateShouldExecuteScripts() {
  ButtonScriptManager &instance = GetInstance();
  instance.shouldExecuteScripts =
      !Flash::IsUpdating() && instance.isScriptValid;
}

void ButtonScriptManager::Update(const ButtonState &newButtonState,
                                 uint32_t scriptTime) {
  if (!shouldExecuteScripts) [[unlikely]] {
    return;
  }

  if (newButtonState == buttonState) {
    return;
  }

  const ButtonState pressedButtons = newButtonState & ~buttonState;
  const ButtonState releasedButtons = buttonState & ~newButtonState;

  buttonState = newButtonState;
  script.UpdateAllPressButtonState(pressedButtons);
  script.UpdateAllReleasedButtonState(releasedButtons);

  for (const size_t buttonIndex : releasedButtons) {
#if PROFILE_BUTTON_ACTIVITY
    const uint32_t start = Clock::GetMicroseconds();
#endif
#if CONSOLE_LOG_BUTTON_PRESSES
    Console::Printf("Release %zu at %u ms, now: %u ms\n\n", buttonIndex,
                    scriptTime, Clock::GetMilliseconds());
#endif
    ReleaseButton(buttonIndex, scriptTime);

#if PROFILE_BUTTON_ACTIVITY
    const uint32_t end = Clock::GetMicroseconds();
    Console::Printf("Release %zu: %u us\n\n", buttonIndex, end - start);
#endif
  }

  for (const size_t buttonIndex : pressedButtons) {
#if PROFILE_BUTTON_ACTIVITY
    const uint32_t start = Clock::GetMicroseconds();
#endif
#if CONSOLE_LOG_BUTTON_PRESSES
    Console::Printf("Press %zu at %u ms, now: %u ms\n\n", buttonIndex,
                    scriptTime, Clock::GetMilliseconds());
#endif
    PressButton(buttonIndex, scriptTime);

#if PROFILE_BUTTON_ACTIVITY
    const uint32_t end = Clock::GetMicroseconds();
    Console::Printf("Press %zu: %u us\n\n", buttonIndex, end - start);
#endif
  }
  SendButtonStateUpdate();
}

void ButtonScriptManager::ExecuteByteCode(const ScriptByteCode *byteCode) {
  if (Flash::IsUpdating()) [[unlikely]] {
    return;
  }
  script.ExecuteByteCode(byteCode);
}

[[gnu::noinline]]
void ButtonScriptManager::ExecuteScriptIndex(size_t index, uint32_t scriptTime,
                                             const intptr_t *parameters,
                                             size_t parameterCount) {
  if (!shouldExecuteScripts) [[unlikely]] {
    return;
  }
  script.ExecuteScriptIndex(index, scriptTime, parameters, parameterCount);
}

[[gnu::noinline]]
void ButtonScriptManager::ExecuteScript(ButtonScriptId scriptId) {
  ButtonScriptManager &instance = GetInstance();
  if (!instance.shouldExecuteScripts) [[unlikely]] {
    return;
  }

  instance.script.ExecuteScriptId(scriptId, Clock::GetMilliseconds());
}

[[gnu::noinline]]
void ButtonScriptManager::ExecuteScript(ButtonScriptId scriptId,
                                        const intptr_t *parameters,
                                        size_t parameterCount) {
  ButtonScriptManager &instance = GetInstance();
  if (!instance.shouldExecuteScripts) [[unlikely]] {
    return;
  }

  instance.script.ExecuteScriptId(scriptId, Clock::GetMilliseconds(),
                                  parameters, parameterCount);
}

[[gnu::noinline]]
void ButtonScriptManager::ExecuteScriptOffset(size_t scriptOffset) {
  ButtonScriptManager &instance = GetInstance();
  if (!instance.shouldExecuteScripts) [[unlikely]] {
    return;
  }

  GetInstance().script.ExecuteScriptOffset(scriptOffset);
}

void ButtonScriptManager::PressButton(size_t buttonIndex, uint32_t scriptTime) {
  if (combos.IsEmpty()) {
    return TriggerPress(buttonIndex, scriptTime);
  }

  pendingComboButtons.Add().Set(buttonIndex, scriptTime);

  do {
    const ComboMatches matches = Match(pendingComboButtons.GetCount());

    if (matches.partialMatch) {
      if (matches.partialMatch->comboTimeOut == 0) {
        break;
      }
      TimerManager::instance.StartTimer(COMBO_TIMER_ID,
                                        matches.partialMatch->comboTimeOut,
                                        false, this, scriptTime);
      return;
    }

    if (matches.fullMatch != nullptr) {
      TriggerCombo(*matches.fullMatch, scriptTime);
      pendingComboButtons.Reset();
      break;
    }

    const size_t comboLength = pendingComboButtons.GetCount() - 1;
    TriggerMaximumMatch(comboLength);
  } while (pendingComboButtons.IsNotEmpty());

  TimerManager::instance.StopTimer(COMBO_TIMER_ID, scriptTime);
}

void ButtonScriptManager::ReleaseButton(size_t buttonIndex,
                                        uint32_t scriptTime) {
  if (combos.IsEmpty()) {
    return TriggerRelease(buttonIndex, scriptTime);
  }

  TimerManager::instance.StopTimer(COMBO_TIMER_ID, scriptTime);

  // If the index is in the pending list, then trigger all items up to and
  // including the entry with index.
  for (size_t i = 0; i < pendingComboButtons.GetCount(); ++i) {
    if (pendingComboButtons[i].buttonIndex == buttonIndex) {
      TriggerPendingComboButtons(i + 1);
      break;
    }
  }

  if (activeComboButtonState.IsClear(buttonIndex)) {
    return TriggerRelease(buttonIndex, scriptTime);
  }
  activeComboButtonState.Clear(buttonIndex);

  for (Combo &combo : combos) {
    if (combo.isPressed && combo.buttonState.IsSet(buttonIndex)) {
      if (!combo.isReleased) {
        combo.isReleased = true;
        script.ExecuteScriptCallback(combo.byteCode, combo.releaseScriptOffset,
                                     scriptTime);
      }
      combo.isPressed = (activeComboButtonState & combo.buttonState).IsAnySet();
    }
  }
}

void ButtonScriptManager::Run(intptr_t id) {
  TriggerPendingComboButtons(pendingComboButtons.GetCount());
}

void ButtonScriptManager::TriggerPendingComboButtons(size_t count) {
  while (count) {
    count -= TriggerMaximumMatch(count);
  }
}

size_t ButtonScriptManager::TriggerMaximumMatch(size_t maxComboLength) {
  for (size_t comboLength = maxComboLength; comboLength > 0; --comboLength) {
    const ComboMatches matches = Match(comboLength);
    if (matches.fullMatch != nullptr) {
      const uint32_t scriptTime =
          pendingComboButtons[comboLength - 1].scriptTime;
      pendingComboButtons.PopFrontCount(comboLength);
      TriggerCombo(*matches.fullMatch, scriptTime);
      return comboLength;
    }
  }

  const PendingComboButton button = pendingComboButtons.Front();
  pendingComboButtons.PopFront();
  TriggerPress(button.buttonIndex, button.scriptTime);
  return 1;
}

void ButtonScriptManager::TriggerCombo(Combo &combo, uint32_t scriptTime) {
  combo.isPressed = true;
  combo.isReleased = false;
  activeComboButtonState |= combo.buttonState;
  script.ExecuteScriptCallback(combo.byteCode, combo.pressScriptOffset,
                               scriptTime);
}

void ButtonScriptManager::TriggerPress(size_t index, uint32_t scriptTime) {
  script.PressButton(index, scriptTime);
}

void ButtonScriptManager::TriggerRelease(size_t index, uint32_t scriptTime) {
  script.ReleaseButton(index, scriptTime);
}

ComboMatches ButtonScriptManager::Match(size_t buttonCount) {
  const ButtonState state = pendingComboButtons.CreateButtonState(buttonCount);
  ComboMatches matches;
  for (Combo &combo : combos) {
    switch (combo.Match(pendingComboButtons, buttonCount, state)) {
    case ComboMatch::NO_MATCH:
      break;
    case ComboMatch::PARTIAL_MATCH:
      matches.partialMatch = &combo;
      break;
    case ComboMatch::FULL_MATCH:
      matches.fullMatch = &combo;
      break;
    }
  }
  return matches;
}

#if !defined(BUTTON_COUNT)
#define BUTTON_COUNT 64
#endif

void ButtonScriptManager::SendButtonStateUpdate(
    const ButtonState &state) const {
  if (Console::IsEventEnabled(ConsoleEvent::BUTTON_STATE)) {
    constexpr size_t BUTTON_BYTES = (BUTTON_COUNT + 7) / 8;
    Console::Printf("EV e: b\nd: %b\n\n", &state, BUTTON_BYTES);
  }
}

void ButtonScriptManager::SendButtonStateUpdate() const {
  if (allowButtonStateUpdates) {
    SendButtonStateUpdate(buttonState);
  }
}

void ButtonScriptManager::SetAllowButtonStateUpdates(bool value) {
  if (value == allowButtonStateUpdates) {
    return;
  }
  allowButtonStateUpdates = value;
  if (value) {
    SendButtonStateUpdate();
  } else {
    static constexpr ButtonState emptyButtonState = {};
    SendButtonStateUpdate(emptyButtonState);
  }
}

//---------------------------------------------------------------------------

void ButtonScriptManager::AddCombo(bool isOrdered, int comboTimeOut,
                                   const uint8_t *buttonList,
                                   const ScriptByteCode *byteCode,
                                   size_t pressScriptOffset,
                                   size_t releaseScriptOffset) {
  if (combos.IsFull()) {
    Console::Printf("AddCombo ignored - list full\n\n");
    return;
  }

  for (Combo &combo : combos) {
    if (combo.buttonList == buttonList) {
      Console::Printf(
          "AddCombo warning - replacing previously registered combo\n\n");
      combo.Set(isOrdered, comboTimeOut, buttonList, byteCode,
                pressScriptOffset, releaseScriptOffset);
      return;
    }
  }

  Combo &combo = combos.Add();
  combo.Set(isOrdered, comboTimeOut, buttonList, byteCode, pressScriptOffset,
            releaseScriptOffset);
}

void ButtonScriptManager::ResetCombos() {
  for (size_t i = 0; i < combos.GetCount(); ++i) {
    Combo &combo = combos[i];
    if (combo.isPressed && !combo.isReleased) {
      combo.isReleased = true;
      script.ExecuteScriptCallback(combo.byteCode, combo.releaseScriptOffset,
                                   Clock::GetMilliseconds());
    }
  }
  ResetComboData();
}

void ButtonScriptManager::ResetComboData() {
  pendingComboButtons.Reset();
  activeComboButtonState.ClearAll();
  combos.Reset();
}

void ButtonScriptManager::CancelAllCombosForByteCode(
    const Interval<const uint8_t *> &byteCodeRange) {
  for (size_t i = combos.GetCount(); i != 0;) {
    --i;
    const Combo &combo = combos[i];
    if (byteCodeRange.Contains(
            combo.byteCode->GetScriptData<uint8_t>(combo.pressScriptOffset)) ||
        byteCodeRange.Contains(combo.byteCode->GetScriptData<uint8_t>(
            combo.releaseScriptOffset))) {
      combos.RemoveIndex(i);
      Console::Printf("Removed stale combo\n\n");
    }
  }
}

//---------------------------------------------------------------------------

void ButtonScriptManager::Tick(uint32_t scriptTime) {
  script.SetScriptTime(scriptTime);
  if (hasTickScript) [[unlikely]] {
    script.ExecuteTickScript(scriptTime);
  }
  TimerManager::instance.ProcessTimers(scriptTime);
}

//---------------------------------------------------------------------------

void ButtonScriptManager::Reset() {
  ResetComboData();
  script.Reset();
  ButtonScript::RemoveScriptTimers();

  isScriptValid = script.IsValid();
  shouldExecuteScripts = !Flash::IsUpdating() && isScriptValid;
  hasTickScript = isScriptValid && HasTickScript();
  if (!shouldExecuteScripts) [[unlikely]] {
    return;
  }

  script.SetReinit(true);
  script.ExecuteInitScript(Clock::GetMilliseconds());
  script.SetReinit(false);
}

//---------------------------------------------------------------------------

void ButtonScriptManager::CallScript(ButtonScriptId scriptId, const char *p) {
  while (*p) {
    if (Ascii::IsWhitespace(*p)) {
      ++p;
      continue;
    }

    int parameter;
    const char *next = Str::ParseInteger(&parameter, p);
    if (!next) {
      Console::Printf("ERR Unable to parse parameter %s\n\n", p);
      return;
    }
    script.Push(parameter);
    p = next;
  }

  Console::SendOk();

  ExecuteScript(scriptId);
}

void ButtonScriptManager::CallScript_Binding(void *context,
                                             const char *commandLine) {
  const char *p = Str::FindFirst(commandLine, ' ');
  if (!p) {
    Console::Printf("ERR No scriptId specified\n\n");
    return;
  }

  ButtonScriptId scriptId;
  p = Str::ParseInteger((int *)&scriptId, p + 1, false);
  if (!p) {
    Console::Printf("ERR Unable to parse scriptId\n\n");
    return;
  }
  if (scriptId >= ButtonScriptId::COUNT) {
    Console::Printf("ERR Invalid scriptId\n\n");
    return;
  }

  ButtonScriptManager *manager = (ButtonScriptManager *)context;
  intptr_t *stackTop = manager->script.GetStackTop();
  manager->CallScript(scriptId, p);
  manager->script.SetStackTop(stackTop);
}

void ButtonScriptManager::PrintScriptGlobals_Binding(void *context,
                                                     const char *commandLine) {
  ((ButtonScriptManager *)context)->script.PrintScriptGlobals();
}

void ButtonScriptManager::RunScript_Binding(void *context,
                                            const char *commandLine) {
  const char *p = Str::FindFirst(commandLine, ' ');
  if (!p) {
    Console::Printf("ERR Missing script byte code\n\n");
    return;
  }

  alignas(ScriptByteCode) static uint8_t buffer[Console::BUFFER_SIZE * 3 / 4];

  ButtonScriptManager *manager = (ButtonScriptManager *)context;
  ScriptByteCode *byteCode = (ScriptByteCode *)buffer;

  manager->CancelAllScriptsForByteCode(byteCode, sizeof(buffer));

  size_t byteCodeLength = Base64::Decode(buffer, (const uint8_t *)p + 1);
  if (byteCodeLength == 0 || !byteCode->IsValid()) {
    Console::Printf("ERR Invalid byte code\n\n");
    return;
  }

  Console::SendOk();
  manager->ExecuteByteCode(byteCode);
}

void ButtonScriptManager::AddConsoleCommands(Console &console) {
  console.RegisterCommand("call_script",
                          "Calls scripts registered with setScript",
                          CallScript_Binding, this);
  console.RegisterCommand("print_script_globals", "Prints script global values",
                          PrintScriptGlobals_Binding, this);
  console.RegisterCommand("run_script", "Runs script bytecode",
                          RunScript_Binding, this);
}

//---------------------------------------------------------------------------
