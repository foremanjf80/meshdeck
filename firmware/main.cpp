/*
 * MeshDeck OS - standalone MeshCore firmware for the LilyGo T-Deck
 *
 * Built on the open-source MeshCore stack (MIT licence).
 * Turns the T-Deck into a self-contained mesh communicator:
 * chat UI, offline map, repeater tools, noise monitor, terminal and more.
 * The companion link (Bluetooth by default, or USB / WiFi, see DeckLink.h)
 * stays available, so the phone and web apps still work too.
 */

#include <Arduino.h>
#include <Mesh.h>
#include <SPIFFS.h>
#include "MyMesh.h"

DataStore store(SPIFFS, rtc_clock);

#include "DeckLink.h"
DeckLink serial_interface;          // companion app link: Bluetooth, USB or WiFi

#include "ui/UITask.h"
#include "ui/GpsPower.h"
#include "ui/GpsBaud.h"
UITask ui_task(&board, &serial_interface);

StdRNG fast_rng;
SimpleMeshTables tables;
// MyMesh holds the contacts table and more (~79 KB). As a plain global it sat
// in internal RAM, which Bluetooth, WiFi, TLS and the voice codec all need, so
// it is built in PSRAM at the start of setup() instead (internal RAM only if
// PSRAM fails). Everything else reaches it through the same name or a pointer.
#include <new>
#include <esp_heap_caps.h>
static MyMesh* g_mesh = nullptr;
#define the_mesh (*g_mesh)

static void createMesh() {
  void* mem = heap_caps_malloc(sizeof(MyMesh), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  const bool in_psram = mem != nullptr;
  if (!mem) mem = heap_caps_malloc(sizeof(MyMesh), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!mem) { Serial.println("FATAL: no memory for the mesh"); while (1) delay(1000); }
  g_mesh = new (mem) MyMesh(radio_driver, fast_rng, rtc_clock, tables, store, &ui_task);
  Serial.printf("mesh object: %u bytes in %s\n", (unsigned)sizeof(MyMesh), in_psram ? "PSRAM" : "internal RAM");
}

void halt() {
  while (1);
}

void setup() {
  // The companion link is needed before the USB log starts: with the app on
  // USB, 'Serial' is never started, so no log line can land in its frames.
  // (A failed mount here is fixed by the SPIFFS.begin(true) further down.)
  if (SPIFFS.begin(false)) DeckLink::loadCfg();
  const uint8_t link = DeckLink::savedMode();
  if (link == DeckLink::LINK_USB) DeckLink::quietUsbLogs();
  else Serial.begin(115200);
  createMesh();

  board.begin();

  // Bring the display + input hardware up first so we can show a boot splash
  ui_task.earlyInit();

  if (!radio_init()) {
    ui_task.fatalError("Radio init failed");
    halt();
  }

  fast_rng.begin(radio_driver.getRngSeed());

  ui_task.bootStatus("loading storage...");
  SPIFFS.begin(true);
  store.begin();

  ui_task.bootStatus("starting mesh...");
  the_mesh.begin(true);

  ui_task.bootStatus(link == DeckLink::LINK_USB  ? "starting USB app link..." :
                     link == DeckLink::LINK_WIFI ? "starting WiFi app link..." : "starting bluetooth...");
  // Bluetooth switched off in the Quick panel: leave its radio off until it
  // is switched on again (lets WiFi skip modem sleep for the Remote screen).
  // With the app on USB or WiFi, the Bluetooth radio is not started at all.
  serial_interface.begin(link, BLE_NAME_PREFIX, the_mesh.getNodePrefs()->node_name, the_mesh.getBLEPin(),
                         UITask::loadBluetoothOn());
  the_mesh.startInterface(serial_interface);
  serial_interface.endBoot();

  // Recover + cleanly (re)start I2C, then probe keyboard/touch, RIGHT BEFORE the
  // sensor scan - so the bus is healthy and the scan (and every later read) is
  // fast, and nothing can undo the timeout in between.
  ui_task.hw.initI2CDevices();

  ui_task.bootStatus("starting sensors...");
#if ENV_INCLUDE_GPS == 1
  gpsWakeAtBoot();
#endif
  sensors.begin();

#if ENV_INCLUDE_GPS == 1
  // A module at a different serial speed than the build's GPS_BAUD_RATE never
  // gets a fix; find the speed it really uses (only when a GPS was found).
  bool gps_found = false;
  for (int i = 0; i < sensors.getNumSettings(); i++) {
    const char* name = sensors.getSettingName(i);
    if (name && strcmp(name, "gps") == 0) gps_found = true;
  }
  if (gps_found) {
    ui_task.bootStatus("checking GPS...");
    gpsBaudAutodetect();
  }
  the_mesh.applyGpsPrefs();
#endif

  ui_task.bootStatus("starting ui...");
  ui_task.begin(&the_mesh, &sensors, the_mesh.getNodePrefs());
#if ENV_INCLUDE_GPS == 1
  if (gpsBaudSwitched())
    ui_task.termLog(C_TERM_SYS, "gps: module talks at %lu baud, switched to it",
                    (unsigned long)gpsBaudDetected());
#endif

  board.onBootComplete();
}

void loop() {
  the_mesh.loop();
  sensors.loop();
  ui_task.loop();
  rtc_clock.tick();
}
