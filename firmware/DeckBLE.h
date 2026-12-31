#pragma once
/*
 * DeckBLE - the Bluetooth companion link, started only when it is wanted.
 *
 * Wraps MeshCore's SerialBLEInterface. When Bluetooth is switched off in the
 * Quick panel, the Bluetooth radio is not started at boot at all; it starts
 * the first time Bluetooth is switched on. With the Bluetooth radio idle,
 * WiFi may run without modem sleep (the ESP32 aborts if modem sleep is turned
 * off while Bluetooth runs), which the Remote screen uses for quick replies.
 */

#include <WiFi.h>
#include <esp_bt.h>
#include <esp_gap_ble_api.h>
#include <helpers/esp32/SerialBLEInterface.h>

class DeckBLE : public BaseSerialInterface {
  SerialBLEInterface _ble;
  const char* _prefix = nullptr;
  char* _name = nullptr;
  uint32_t _pin = 0;
  bool _started = false;
  bool _hold = false;     // boot with Bluetooth off: ignore the mesh's enable()
  bool _clear_bonds = false;    // forget paired phones once (the PIN changed)
  bool _bonds_cleared = false;

  void start() {
    if (_started) return;
    // Bluetooth needs WiFi modem sleep on, or the ESP32 aborts
    WiFi.setSleep(true);
    _ble.begin(_prefix, _name, _pin);
    _started = true;
    if (_clear_bonds) { clearBonds(); _clear_bonds = false; _bonds_cleared = true; }
  }

  // A bonded phone reconnects with its stored keys and is never asked for the
  // PIN again, so a new PIN only locks old phones out once their bonds go.
  static void clearBonds() {
    int n = esp_ble_get_bond_device_num();
    if (n <= 0) return;
    esp_ble_bond_dev_t* list = (esp_ble_bond_dev_t*)malloc(sizeof(esp_ble_bond_dev_t) * n);
    if (!list) return;
    if (esp_ble_get_bond_device_list(&n, list) == ESP_OK)
      for (int i = 0; i < n; i++) esp_ble_remove_bond_device(list[i].bd_addr);
    free(list);
  }

public:
  // start_now = false leaves the Bluetooth radio off until enable() after boot;
  // clear_bonds forgets every paired phone when the radio starts
  void begin(const char* prefix, char* name, uint32_t pin, bool start_now, bool clear_bonds = false) {
    _prefix = prefix; _name = name; _pin = pin;
    _clear_bonds = clear_bonds;
    _hold = !start_now;
    if (start_now) start();
  }
  // True once, after the bonds asked for in begin() were cleared
  bool takeBondsCleared() { bool c = _bonds_cleared; _bonds_cleared = false; return c; }
  // Call once the mesh has taken the interface (its enable() is then done)
  void endBoot() { _hold = false; }

  void enable() override {
    if (_hold) return;
    start();
    _ble.enable();
  }
  void disable() override { if (_started) _ble.disable(); }
  bool isEnabled() const override { return _started && _ble.isEnabled(); }
  bool isConnected() const override { return _started && _ble.isConnected(); }
  bool isWriteBusy() const override { return _started && _ble.isWriteBusy(); }
  size_t writeFrame(const uint8_t src[], size_t len) override {
    return _started ? _ble.writeFrame(src, len) : 0;
  }
  size_t checkRecvFrame(uint8_t dest[]) override {
    return _started ? _ble.checkRecvFrame(dest) : 0;
  }

  // True when the Bluetooth radio is not running, so WiFi may skip modem sleep
  static bool radioIdle() {
    return esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_IDLE;
  }
};
