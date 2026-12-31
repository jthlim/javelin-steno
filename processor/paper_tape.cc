//---------------------------------------------------------------------------

#include "paper_tape.h"
#include "../button_script_manager.h"
#include "../console.h"

//---------------------------------------------------------------------------

void PaperTape::Process(const StenoKeyState &value, StenoAction action) {
  if (action != StenoAction::TRIGGER) {
    return;
  }

  const StenoStroke stroke = value.ToStroke();
  EmitPaperTapeEvent(stroke, nullptr, 0, nullptr);
}

void PaperTape::PrintInfo() const {}

void PaperTape::EmitPaperTapeEvent(StenoStroke stroke, const char *definition,
                                   size_t undoCount,
                                   const char *dictionaryName) {
  if (ButtonScriptManager::HasScript(ButtonScriptId::PAPER_TAPE_EVENT)) {
    char strokeBuffer[StenoStroke::MAX_STRING_LENGTH];
    stroke.ToString(strokeBuffer);

    intptr_t parameters[3];
    parameters[0] = ButtonScriptManager::GetStringOffset(strokeBuffer);
    parameters[1] = ButtonScriptManager::GetStringOffset(definition ?: "");
    parameters[2] = undoCount;

    ButtonScriptManager::ExecuteScript(ButtonScriptId::PAPER_TAPE_EVENT,
                                       parameters, 3);
  }

  if (Console::IsEventEnabled(ConsoleEvent::PAPER_TAPE)) {
    Console::Printf("EV e: p\no: %t\n", &stroke);
    if (undoCount != 0) {
      Console::Printf("u: %zu\n", undoCount);
    }
    if (dictionaryName) {
      Console::Printf("d: %Y\n", dictionaryName);
    }
    if (definition) {
      Console::Printf("t: %Y\n", definition);
    }
    Console::Printf("\n");
  }
}

//---------------------------------------------------------------------------
