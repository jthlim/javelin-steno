//---------------------------------------------------------------------------

#include "connection.h"
#include "../console.h"
#include "../split/split_usb_status.h"
#include "ble.h"
#include "usb_status.h"

//---------------------------------------------------------------------------

ConnectionId Connection::preferredConnections[3] = {
    ConnectionId::USB,
    ConnectionId::USB_PAIR,
    ConnectionId::BLE,
};

//---------------------------------------------------------------------------

bool Connection::IsConnected(ConnectionId connectionId) {
  switch (connectionId) {
  case ConnectionId::ACTIVE:
    return Ble::IsConnected() || UsbStatus::instance.IsConnected() ||
           SplitUsbStatus::instance.IsConnected();
  case ConnectionId::BLE:
    return Ble::IsConnected();
  case ConnectionId::USB:
    return UsbStatus::instance.IsConnected();
  case ConnectionId::USB_PAIR:
    return SplitUsbStatus::instance.IsConnected();
  case ConnectionId::BLE_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE_PAIR:
    return false;
  }
  return false;
}

ConnectionId Connection::GetActiveConnection() {
  for (const ConnectionId connectionId : preferredConnections) {
    switch (connectionId) {
    case ConnectionId::ACTIVE:
      continue;
    case ConnectionId::BLE:
      if (Ble::IsConnected()) {
        return ConnectionId::BLE;
      }
      continue;
    case ConnectionId::USB:
      if (UsbStatus::instance.IsConnected()) {
        return ConnectionId::USB;
      }
      continue;
    case ConnectionId::USB_PAIR:
      if (SplitUsbStatus::instance.IsConnected()) {
        return ConnectionId::USB_PAIR;
      }
      continue;
    case ConnectionId::BLE_CONSOLE:
    case ConnectionId::SERIAL_CONSOLE:
    case ConnectionId::SERIAL_CONSOLE_PAIR:
      continue;
    }
  }
  return ConnectionId::NONE;
}

KeyboardLedStatus Connection::GetActiveKeyboardLedStatus() {
  switch (GetActiveConnection()) {
  case ConnectionId::NONE:
    return KeyboardLedStatus(0);

  case ConnectionId::USB:
    return UsbStatus::instance.GetKeyboardLedStatus();

  case ConnectionId::USB_PAIR:
    return SplitUsbStatus::instance.GetKeyboardLedStatus();

  case ConnectionId::BLE:
    return Ble::GetActiveKeyboardLedStatus();

  case ConnectionId::BLE_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE_PAIR:
    return KeyboardLedStatus(0);
  }
  return KeyboardLedStatus(0);
}

void Connection::SetPreferredConnection(ConnectionId first, ConnectionId second,
                                        ConnectionId third) {
  preferredConnections[0] = first;
  preferredConnections[1] = second;
  preferredConnections[2] = third;

  UpdateKeyboardProtocol();
}

bool Connection::IsPairConnected(PairConnectionId pairConnectionId) {
  switch (pairConnectionId) {
  case PairConnectionId::ACTIVE:
    return Split::IsPairConnected() || Ble::IsPairConnected();
  case PairConnectionId::BLE:
    return Ble::IsPairConnected();
  case PairConnectionId::CABLE:
    return Split::IsPairConnected();
  }
  return false;
}

PairConnectionId Connection::GetActivePairConnection() {
  if (Split::IsPairConnected()) {
    return PairConnectionId::CABLE;
  }
  if (Ble::IsPairConnected()) {
    return PairConnectionId::BLE;
  }
  return PairConnectionId::NONE;
}

void Connection::UpdateKeyboardProtocol() {
  switch (GetActiveConnection()) {
  case ConnectionId::NONE:
    UpdateKeyboardProtocol(false);
    break;

  case ConnectionId::USB:
    UpdateKeyboardProtocol(
        UsbStatus::instance.IsBootProtocol());
    break;

  case ConnectionId::USB_PAIR:
    UpdateKeyboardProtocol(
        SplitUsbStatus::instance.IsBootProtocol());
    break;

  case ConnectionId::BLE:
    UpdateKeyboardProtocol(Ble::IsBootProtocol());
    break;

  case ConnectionId::BLE_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE_PAIR:
    __builtin_trap();
  }
}

[[gnu::weak]] void Connection::UpdateKeyboardProtocol(bool isBootProtocol) {}

bool Connection::IsHostSleeping(ConnectionId connectionId) {
  const ConnectionId activeConnectionId = connectionId == ConnectionId::ACTIVE
                                              ? GetActiveConnection()
                                              : connectionId;
  switch (activeConnectionId) {
  case ConnectionId::NONE:
    return false;
  case ConnectionId::BLE:
    return Ble::IsSleeping();
  case ConnectionId::USB:
    return UsbStatus::instance.IsSleeping();
  case ConnectionId::USB_PAIR:
    return SplitUsbStatus::instance.IsSleeping();
  case ConnectionId::BLE_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE:
  case ConnectionId::SERIAL_CONSOLE_PAIR:
    __builtin_trap();
  }
  return false;
}

//---------------------------------------------------------------------------

void Connection::PrintInfo() {
#if JAVELIN_BLE || JAVELIN_SPLIT
  static constexpr const char *NAMES[] = {"none", "ble", "usb", "usb2"};

  Console::Printf("Connections\n");
#if JAVELIN_BLE
  Console::Printf("  BLE: %s\n",
                  Ble::IsConnected()
                      ? Ble::IsSleeping() ? "true (asleep)" : "true"
                      : "false");
#endif
  Console::Printf("  USB: %s\n", UsbStatus::instance.IsConnected()
                                     ? UsbStatus::instance.IsSleeping()
                                           ? "true (asleep)"
                                           : "true"
                                     : "false");
#if JAVELIN_SPLIT
  Console::Printf("  USB2: %s\n", SplitUsbStatus::instance.IsConnected()
                                      ? SplitUsbStatus::instance.IsSleeping()
                                            ? "true (asleep)"
                                            : "true"
                                      : "false");
#endif
  Console::Printf("  Active: %s\n", NAMES[(size_t)GetActiveConnection()]);

#if JAVELIN_BLE
  Console::Printf("  BLE Pair: %B\n", Ble::IsPairConnected());
#endif
#if JAVELIN_SPLIT
  Console::Printf("  Cable Pair: %B\n", Split::IsPairConnected());
#endif

#endif
}

//---------------------------------------------------------------------------
