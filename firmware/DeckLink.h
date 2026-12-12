#pragma once
/*
 * DeckLink - the companion app link: Bluetooth (default), USB or WiFi.
 *
 * The mesh talks to one BaseSerialInterface; this one hands every call to the
 * link chosen in Settings -> Companion link. The choice is read once at boot
 * (switching needs a restart) and kept in its own small file, /companion.cfg.
 *
 *  - Bluetooth: DeckBLE, exactly as before.
 *  - USB: MeshCore's serial framing ('<' / '>' + 2-byte length) on the USB
 *    port. The USB debug log is off in this mode (main.cpp never starts it),
 *    so nothing else writes into the app's byte stream.
 *  - WiFi: MeshCore's SerialWifiInterface (TCP, port 5000, same framing as
 *    MeshCore's WiFi companion builds), listening while MeshDeck's WiFi is
 *    connected. There is no password on it: anyone on the same network can
 *    use the node, so it is off unless chosen.
 *
 * The USB and WiFi parts are only allocated in their own mode, so the default
 * Bluetooth build costs no extra RAM.
 */

#include <helpers/BaseSerialInterface.h>
#include "DeckBLE.h"

class SerialWifiInterface;
class DeckUsbLink;

class DeckLink : public BaseSerialInterface {
public:
  enum : uint8_t { LINK_BLE = 0, LINK_USB = 1, LINK_WIFI = 2, LINK_COUNT = 3 };
  static const uint16_t WIFI_PORT = 5000;     // MeshCore's TCP companion port

  // ---- /companion.cfg (read with SPIFFS mounted) ----
  static void loadCfg();                      // once at boot, before begin()
  static uint8_t savedMode() { return s_saved; }   // used from the next start
  static void saveMode(uint8_t m);
  static void requestBondClear();             // forget paired phones at next start
  static const char* modeName(uint8_t m);     // "Bluetooth" / "USB" / "WiFi"

  // The running link (one instance, set by begin())
  static DeckLink* current() { return s_cur; }
  static uint8_t runningMode() { return s_cur ? s_cur->_mode : LINK_BLE; }
  static bool restartPending() { return s_cur && s_saved != s_cur->_mode; }

  // Turn off the system log output that would land on the USB port (USB mode)
  static void quietUsbLogs();

  void begin(uint8_t mode, const char* prefix, char* name, uint32_t pin, bool ble_on);
  void endBoot() { _ble.endBoot(); }
  uint8_t mode() const { return _mode; }
  bool usbReady() const { return _usb != nullptr; }   // USB driver installed
  bool wifiListening() const { return _wifi != nullptr; }

  // BaseSerialInterface
  void enable() override;
  void disable() override;
  bool isEnabled() const override;
  bool isConnected() const override;
  bool isWriteBusy() const override;
  size_t writeFrame(const uint8_t src[], size_t len) override;
  size_t checkRecvFrame(uint8_t dest[]) override;

private:
  static uint8_t s_saved;
  static bool s_clear_bonds;
  static DeckLink* s_cur;
  static void saveCfg();

  DeckBLE _ble;
  uint8_t _mode = LINK_BLE;
  bool _enabled = false;
  DeckUsbLink* _usb = nullptr;
  SerialWifiInterface* _wifi = nullptr;
  bool _wifi_up = false;
  uint32_t _wifi_check_ms = 0;

  void wifiPoll();
};
