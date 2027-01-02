//---------------------------------------------------------------------------

#include "console_input_buffer.h"
#include "console.h"
#include "str.h"
#include <string.h>

//---------------------------------------------------------------------------

ConsoleInputBuffer::Data ConsoleInputBuffer::instance;

//---------------------------------------------------------------------------

inline QueueEntry<ConsoleInputBuffer::EntryData> *
ConsoleInputBuffer::Data::CreateEntry(const void *data, size_t length,
                                      ConnectionId connectionId,
                                      uint16_t connectionHandle) {
  QueueEntry<EntryData> *entry = new (length) QueueEntry<EntryData>;
  entry->data.connectionId = connectionId;
  entry->data.connectionHandle = connectionHandle;
  entry->data.length = length;
  memcpy(entry->data.data, data, length);
  return entry;
}

//---------------------------------------------------------------------------

void ConsoleInputBuffer::Data::Add(const uint8_t *data, size_t length,
                                   ConnectionId connectionId,
                                   uint16_t connectionHandle) {
  AddEntry(CreateEntry(data, length, connectionId, connectionHandle));
}

void ConsoleInputBuffer::Data::Process() {
  if (!head) [[likely]] {
    return;
  }

#if JAVELIN_SPLIT
  if (Split::IsSlave() && isConnected && passthroughConsoleToMaster) {
    // This will be dealt with using UpdateBuffer() instead.
    return;
  }
#endif

  while (head) {
    ConsoleWriter::SetConnection(head->data.connectionId,
                                 head->data.connectionHandle);
    Console::instance.HandleInput(head->data.data, head->data.length,
                                  head->data.connectionId);
    RemoveHead();
  }
  ConsoleWriter::SetConnection(ConnectionId::ACTIVE, 0);
}

#if JAVELIN_SPLIT
#if JAVELIN_SPLIT_IS_MASTER

void ConsoleInputBuffer::Data::OnDataReceived(const void *data, size_t length) {
  Add((const uint8_t *)data + 1, length - 1,
      (ConnectionId)((const uint8_t *)data)[0]);
}

#else
void ConsoleInputBuffer::Data::UpdateBuffer(TxBuffer &buffer) {
  if (!head) [[likely]] {
    return;
  }

  if (!passthroughConsoleToMaster) {
    // This will be dealt with using Process() instead.
    return;
  }

  while (head) {
    // Update connectionId
    switch (head->data.connectionId) {
    case ConnectionId::USB:
      head->data.connectionId = ConnectionId::USB_PAIR;
      break;

    case ConnectionId::SERIAL_CONSOLE:
      head->data.connectionId = ConnectionId::SERIAL_CONSOLE_PAIR;
      break;
    }

    if (!buffer.Add(SplitHandlerId::CONSOLE, &head->data.connectionId,
                    head->data.length + 1)) {
      return;
    }

    RemoveHead();
  }
}

void ConsoleInputBuffer::Data::OnTransmitConnectionReset() {
  if (isConnected && passthroughConsoleToMaster) {
    if (Split::IsSlave()) {
      Console::SendReinitialize();
    }
  }
  isConnected = false;
}

void ConsoleInputBuffer::Data::OnTransmitConnected() {
  bool wasConnected = isConnected;
  isConnected = true;
  if (!wasConnected) {
    if (Split::IsSlave()) {
      Console::SendReinitialize();
    }
  }
}

#endif
#endif

#if JAVELIN_SPLIT
void ConsoleInputBuffer::SetConsoleModeBinding(void *context,
                                               const char *commandLine) {
  const char *mode = Str::FindFirst(commandLine, ' ');
  if (!mode) {
    Console::Printf("ERR No console mode specified\n\n");
    return;
  }

  ++mode;
  if (Str::Eq(mode, "passthrough")) {
    Console::SendOk();
    Console::Flush();
    if (instance.passthroughConsoleToMaster) {
      return;
    }
    instance.passthroughConsoleToMaster = true;
    Console::SendReinitialize();
  } else if (Str::Eq(mode, "local")) {
    Console::SendOk();
    Console::Flush();
    if (!instance.passthroughConsoleToMaster) {
      return;
    }
    Console::SendReinitialize();
    instance.passthroughConsoleToMaster = false;
  } else {
    Console::Printf("ERR Unable to set console mode: \"%s\"\n\n", mode);
    Console::Flush();
    return;
  }
}

void ConsoleInputBuffer::AddConsoleCommands(Console &console) {
  console.RegisterCommand(
      "set_console_mode",
      "Controls where console commands are run [\"passthrough\", \"local\"]",
      &ConsoleInputBuffer::SetConsoleModeBinding, nullptr);
}

#endif

//---------------------------------------------------------------------------
