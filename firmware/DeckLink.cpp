#include "DeckLink.h"
#include <SPIFFS.h>
#include <WiFi.h>
#include <new>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <rom/ets_sys.h>
#include <driver/usb_serial_jtag.h>
#include <soc/usb_serial_jtag_struct.h>
#include <hal/usb_serial_jtag_ll.h>
#include <helpers/esp32/SerialWifiInterface.h>

#define COMPANION_FILE "/companion.cfg"

uint8_t DeckLink::s_saved = DeckLink::LINK_BLE;
bool DeckLink::s_clear_bonds = false;
DeckLink* DeckLink::s_cur = nullptr;

// ------------------------------------------------------------ USB link
//
// The ESP32-S3's own USB port (USB-Serial-JTAG), driven by the ESP-IDF driver
// instead of the Arduino 'Serial' object. 'Serial' is never started in this
// mode, so every Serial.print() in the firmware goes nowhere and can't break
// the app's frames. Framing is MeshCore's serial companion format (see
// ArduinoSerialInterface): app -> radio '<' len_lo len_hi data,
// radio -> app '>' len_lo len_hi data.

class DeckUsbLink {
  enum { IDLE, HDR, LEN1, DATA };
  uint8_t _state = IDLE;
  uint16_t _flen = 0, _rlen = 0;
  uint32_t _last_rx = 0;
  uint8_t _rx[MAX_FRAME_SIZE];
  uint8_t _in[64];
  int _in_len = 0, _in_pos = 0;
  uint16_t _sof = 0;
  uint32_t _sof_ms = 0;
  bool _plugged = false;
  bool _app = false;          // an app sent a frame since the cable went in

public:
  bool begin() {
    usb_serial_jtag_driver_config_t cfg;
    cfg.tx_buffer_size = 64;     // unused: write() fills the FIFO itself
    cfg.rx_buffer_size = 1024;   // no flow control into it: room for a burst of commands
    return usb_serial_jtag_driver_install(&cfg) == ESP_OK;
  }

  // A host (computer/phone) is on the cable when its 1 ms start-of-frame
  // counter keeps moving; a plain charger sends none.
  void poll() {
    uint16_t f = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    uint32_t now = millis();
    if (f != _sof) { _sof = f; _sof_ms = now ? now : 1; }
    _plugged = _sof_ms && now - _sof_ms < 250;
    if (!_plugged) { _app = false; _state = IDLE; }
  }
  bool connected() const { return _plugged && _app; }

  // Frames go straight into the port's 64-byte hardware FIFO. (ESP-IDF 4.4's
  // usb_serial_jtag_write_bytes() only queues them: its send interrupt never
  // starts when the FIFO is already empty, so nothing reached the computer
  // and the queue filled up.) If the computer stops reading - app closed,
  // cable still in - the FIFO stays full: drop the frame after a short wait
  // and treat the app as gone until it sends again, so the UI never stalls.
  size_t write(const uint8_t src[], size_t len) {
    if (len > MAX_FRAME_SIZE || !connected()) return 0;
    uint8_t pkt[3 + MAX_FRAME_SIZE];
    pkt[0] = '>';
    pkt[1] = len & 0xFF;
    pkt[2] = len >> 8;
    memcpy(&pkt[3], src, len);
    const size_t n = 3 + len;
    size_t off = 0;
    const uint32_t t0 = millis();
    while (off < n) {
      if (usb_serial_jtag_ll_txfifo_writable()) {
        off += usb_serial_jtag_ll_write_txfifo(pkt + off, n - off);
        usb_serial_jtag_ll_txfifo_flush();
      } else if (millis() - t0 > 30) {
        _app = false;
        return 0;
      } else {
        delay(1);
      }
    }
    return len;
  }

  size_t recv(uint8_t dest[]) {
    // a frame cut off half way (app closed/restarted): start over
    if (_state != IDLE && millis() - _last_rx > 1000) _state = IDLE;
    for (;;) {
      if (_in_pos >= _in_len) {
        int n = usb_serial_jtag_read_bytes(_in, sizeof(_in), 0);
        if (n <= 0) return 0;
        _in_len = n; _in_pos = 0;
        _last_rx = millis();
      }
      uint8_t c = _in[_in_pos++];
      switch (_state) {
        case IDLE: if (c == '<') _state = HDR; break;
        case HDR:  _flen = c; _state = LEN1; break;
        case LEN1:
          _flen |= (uint16_t)c << 8;
          _rlen = 0;
          _state = _flen > 0 ? DATA : IDLE;
          break;
        default:
          if (_rlen < MAX_FRAME_SIZE) _rx[_rlen] = c;   // the rest of an oversized frame is dropped
          if (++_rlen >= _flen) {
            uint16_t n = _flen > MAX_FRAME_SIZE ? MAX_FRAME_SIZE : _flen;
            memcpy(dest, _rx, n);
            _state = IDLE;
            _app = true;
            return n;
          }
      }
    }
  }
};

// Build a link object in PSRAM when there is some (internal RAM otherwise)
template <class T> static T* newLink() {
  void* mem = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!mem) mem = heap_caps_malloc(sizeof(T), MALLOC_CAP_8BIT);
  return mem ? new (mem) T() : nullptr;
}
template <class T> static void freeLink(T* p) {
  if (!p) return;
  p->~T();
  heap_caps_free(p);
}

// ------------------------------------------------------------ settings file

void DeckLink::loadCfg() {
  s_saved = LINK_BLE;
  s_clear_bonds = false;
  File f = SPIFFS.open(COMPANION_FILE, "r");
  if (!f) return;                       // no file: Bluetooth, as always
  while (f.available()) {
    String s = f.readStringUntil('\n');
    s.trim();
    if (s.startsWith("link=")) {
      int v = s.substring(5).toInt();
      s_saved = (v >= 0 && v < LINK_COUNT) ? (uint8_t)v : LINK_BLE;
    } else if (s == "clearbonds=1") {
      s_clear_bonds = true;
    }
  }
  f.close();
}

void DeckLink::saveCfg() {
  if (s_saved == LINK_BLE && !s_clear_bonds) { SPIFFS.remove(COMPANION_FILE); return; }
  File f = SPIFFS.open(COMPANION_FILE, "w");
  if (!f) return;
  f.printf("link=%u\n", (unsigned)s_saved);
  if (s_clear_bonds) f.print("clearbonds=1\n");
  f.close();
}

void DeckLink::saveMode(uint8_t m) {
  if (m >= LINK_COUNT) m = LINK_BLE;
  s_saved = m;
  saveCfg();
}

void DeckLink::requestBondClear() {
  s_clear_bonds = true;
  saveCfg();
}

const char* DeckLink::modeName(uint8_t m) {
  return m == LINK_USB ? "USB" : m == LINK_WIFI ? "WiFi" : "Bluetooth";
}

void DeckLink::quietUsbLogs() {
  esp_log_level_set("*", ESP_LOG_NONE);   // ESP-IDF logs (also copied to the USB port)
  ets_install_putc2(NULL);                // ROM printf copy to the USB port
}

// ------------------------------------------------------------ the link

void DeckLink::begin(uint8_t mode, const char* prefix, char* name, uint32_t pin, bool ble_on) {
  s_cur = this;
  _mode = mode < LINK_COUNT ? mode : LINK_BLE;
  if (_mode == LINK_BLE) {
    _ble.begin(prefix, name, pin, ble_on, s_clear_bonds);
  } else if (_mode == LINK_USB) {
    _usb = newLink<DeckUsbLink>();
    if (_usb && !_usb->begin()) { freeLink(_usb); _usb = nullptr; }
  }
  // WiFi: the server starts once MeshDeck's WiFi is connected (wifiPoll)
}

// (Re)start the TCP server each time the WiFi connection comes up, so a
// server left over from a dropped connection never lingers.
void DeckLink::wifiPoll() {
  uint32_t now = millis();
  if (now - _wifi_check_ms < 500) return;
  _wifi_check_ms = now;
  bool up = WiFi.status() == WL_CONNECTED;
  if (up && !_wifi_up) {
    freeLink(_wifi);
    _wifi = newLink<SerialWifiInterface>();
    if (_wifi) {
      _wifi->begin(WIFI_PORT);
      if (_enabled) _wifi->enable();
    }
  } else if (!up && _wifi_up) {
    freeLink(_wifi);
    _wifi = nullptr;
  }
  _wifi_up = up;
}

void DeckLink::enable() {
  _enabled = true;
  if (_mode == LINK_BLE) _ble.enable();
  else if (_mode == LINK_WIFI && _wifi) _wifi->enable();
}

void DeckLink::disable() {
  _enabled = false;
  if (_mode == LINK_BLE) _ble.disable();
  else if (_mode == LINK_WIFI && _wifi) _wifi->disable();
}

bool DeckLink::isEnabled() const {
  if (_mode == LINK_BLE) return _ble.isEnabled();
  return _enabled;
}

bool DeckLink::isConnected() const {
  if (_mode == LINK_BLE) return _ble.isConnected();
  if (!_enabled) return false;
  if (_mode == LINK_USB) return _usb && _usb->connected();
  return _wifi && _wifi->isConnected();
}

bool DeckLink::isWriteBusy() const {
  if (_mode == LINK_BLE) return _ble.isWriteBusy();
  return false;
}

size_t DeckLink::writeFrame(const uint8_t src[], size_t len) {
  if (_mode == LINK_BLE) return _ble.writeFrame(src, len);
  if (!_enabled) return 0;
  if (_mode == LINK_USB) return _usb ? _usb->write(src, len) : 0;
  return _wifi ? _wifi->writeFrame(src, len) : 0;
}

size_t DeckLink::checkRecvFrame(uint8_t dest[]) {
  if (_mode == LINK_BLE) {
    size_t n = _ble.checkRecvFrame(dest);
    if (_ble.takeBondsCleared()) { s_clear_bonds = false; saveCfg(); }
    return n;
  }
  if (_mode == LINK_USB) {
    if (!_usb) return 0;
    _usb->poll();
    if (!_enabled) {               // keep the driver's buffer drained
      uint8_t junk[64];
      while (usb_serial_jtag_read_bytes(junk, sizeof(junk), 0) > 0) {}
      return 0;
    }
    return _usb->recv(dest);
  }
  wifiPoll();
  if (!_enabled || !_wifi) return 0;
  return _wifi->checkRecvFrame(dest);
}
