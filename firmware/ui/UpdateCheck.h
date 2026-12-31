#pragma once
/*
 * Update check (Settings > Check for update): is the build on the official
 * web flasher different from this one, and if the user says so, install it
 * over WiFi. Plus the boot-time half of every update: a new build has to run
 * for UPD_CONFIRM_MS before it is marked good; if it crashes or is reset
 * before that, the bootloader goes back to the previous build (ESP-IDF app
 * rollback). Options live in /update.cfg (SPIFFS), not in DeckSettings.
 */
#include <stdint.h>
#include <stddef.h>

class UITask;

#define UPD_CONFIRM_MS 30000UL        // a new build that runs this long is kept

namespace UpdCheck {

enum Channel : uint8_t { CH_STABLE = 0, CH_BETA = 1 };

struct Cfg {
  uint8_t  ver;                       // 1
  uint8_t  chan;                      // 0 = this build's channel, 1 = stable, 2 = beta
  uint8_t  daily;                     // 1 = check once a day while on WiFi (default off)
  uint8_t  rb_noted;                  // 1 = the last rollback was already reported
  uint32_t last_auto;                 // epoch of the last daily check (0 = none / clock unset)
  uint8_t  seen[8];                   // start of the build hash last announced by a daily check
};
extern Cfg cfg;

void begin(UITask& ui);               // UITask::begin: options, rollback state
void loop(UITask& ui);                // UITask::loop: confirm the build, daily check, check / install work

bool     buildIsBeta();
Channel  channel();                   // the channel to check
void     setChannel(Channel ch);      // saves
const char* channelName(Channel ch);  // "Stable" / "Beta"
void     setDaily(bool on);           // saves
bool     newBuildSeen();              // a check since boot found another build on the flasher
bool     newReleaseSeen();            // ...with a higher release number than this build

// ---- check (runs in loop() once requested; takes a few seconds)
enum CheckState : uint8_t { CK_NONE = 0, CK_WAIT, CK_SAME, CK_NEW, CK_FAIL };
struct Remote {
  Channel  chan;
  uint32_t size;                      // bytes of the app image
  uint32_t published;                 // epoch from Last-Modified, 0 = unknown
  int8_t   newer;                     // 1 newer than this build, -1 older, 0 can't tell
  uint8_t  sha[32];                   // app_elf_sha256 from the image's app description
  char     ver[20];                   // release number from the flasher's manifest ("1.3.0"), "" if unknown
  int8_t   rel;                       // vs this build's release number: 1 higher, 0 same, -1 lower, -2 unknown
};
void        requestCheck();           // next loop(): check the current channel
CheckState  checkState();
const Remote& remote();               // valid in CK_SAME / CK_NEW
const char* checkError();             // CK_FAIL

// ---- install (only ever started by the user, from the screen)
enum InstState : uint8_t { IN_IDLE = 0, IN_RUN, IN_DONE, IN_FAIL };
const char* installStart(UITask& ui); // nullptr = started; installs remote()
void        installCancel(const char* why);
InstState   installState();
uint32_t    installHave();
uint32_t    installTotal();
const char* installVersion();         // MeshDeck version mark found in the image, "" if not yet
const char* installError();

}  // namespace UpdCheck
