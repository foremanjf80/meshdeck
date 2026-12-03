/*
 * LOCAL DIAGNOSTIC BUILD ONLY (not for upstream).
 * Asks the GPS module to identify itself in both command languages and
 * writes what comes back to the Terminal:
 *   - u-blox: UBX-MON-VER poll -> software / hardware version, MOD= extension
 *   - CASIC (Quectel L76K etc.): $PCAS06,0 -> $GPTXT firmware text
 * Also lists the NMEA sentence types the module sends and any TXT lines.
 * If neither query gets an answer, commands probably never reach the module.
 */
#include "UITask.h"
#include "GpsBaud.h"
#include <Arduino.h>
#include <string.h>

#if ENV_INCLUDE_GPS == 1

static void ubxPoll(uint8_t cls, uint8_t id) {
  uint8_t f[8] = { 0xB5, 0x62, cls, id, 0, 0, 0, 0 };
  uint8_t a = 0, b = 0;
  for (int i = 2; i < 6; i++) { a += f[i]; b += a; }
  f[6] = a; f[7] = b;
  Serial1.write(f, sizeof(f));
}

static void nmeaSend(const char* body) {   // body without '$' and '*hh'
  uint8_t x = 0;
  for (const char* p = body; *p; p++) x ^= (uint8_t)*p;
  char s[64];
  snprintf(s, sizeof(s), "$%s*%02X\r\n", body, x);
  Serial1.print(s);
}

struct Capture {
  char ids[12][6]; int nids = 0;       // sentence ids seen ("GNRMC")
  char txt[4][64]; int ntxt = 0;       // TXT sentences / PCAS replies
  bool ubx = false; char sw[31] = {0}; char hw[11] = {0}; char mod[31] = {0};
  uint32_t bytes = 0;
};

static void listen(Capture& c, uint32_t ms) {
  char line[100]; int n = -1;
  // UBX frame parser
  uint8_t ub[220]; int un = 0; int ulen = -1;
  const uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    while (Serial1.available()) {
      const uint8_t ch = (uint8_t)Serial1.read();
      c.bytes++;
      // --- UBX ---
      if (un == 0 && ch == 0xB5) { ub[un++] = ch; }
      else if (un == 1) { if (ch == 0x62) ub[un++] = ch; else un = 0; }
      else if (un >= 2) {
        if (un < (int)sizeof(ub)) ub[un++] = ch; else { un = 0; ulen = -1; }
        if (un == 6) ulen = ub[4] | (ub[5] << 8);
        if (ulen >= 0 && un == 6 + ulen + 2) {
          if (ub[2] == 0x0A && ub[3] == 0x04 && ulen >= 40) {
            c.ubx = true;
            memcpy(c.sw, ub + 6, 30); c.sw[30] = 0;
            memcpy(c.hw, ub + 36, 10); c.hw[10] = 0;
            for (int off = 40; off + 30 <= ulen; off += 30) {
              const char* e = (const char*)ub + 6 + off;
              if (!strncmp(e, "MOD=", 4)) { memcpy(c.mod, e, 30); c.mod[30] = 0; }
            }
          }
          un = 0; ulen = -1;
        }
      }
      // --- NMEA ---
      if (ch == '$') { n = 0; continue; }
      if (n < 0) continue;
      if (ch == '\r' || ch == '\n') {
        line[n] = 0;
        if (n >= 5) {
          char id[6]; memcpy(id, line, 5); id[5] = 0;
          bool have = false;
          for (int i = 0; i < c.nids; i++) if (!strcmp(c.ids[i], id)) have = true;
          if (!have && c.nids < 12) strcpy(c.ids[c.nids++], id);
          if ((strstr(id, "TXT") || !strncmp(id, "PCAS", 4)) && c.ntxt < 4) {
            bool dup = false;
            for (int i = 0; i < c.ntxt; i++) if (!strncmp(c.txt[i], line, 63)) dup = true;
            if (!dup) { strncpy(c.txt[c.ntxt], line, 63); c.txt[c.ntxt][63] = 0; c.ntxt++; }
          }
        }
        n = -1;
        continue;
      }
      if (ch < 0x20 || ch > 0x7E || n >= (int)sizeof(line) - 1) { n = -1; continue; }
      line[n++] = (char)ch;
    }
    delay(5);
  }
}

static void logLong(UITask& ui, const char* prefix, const char* s) {
  // the Terminal is ~52 columns wide: split long text over lines
  char buf[60];
  const int w = 44;
  int len = strlen(s);
  for (int i = 0; i < len; i += w) {
    snprintf(buf, sizeof(buf), "%.*s", w, s + i);
    ui.termLog(C_TERM_SYS, "%s%s", i ? "   " : prefix, buf);
  }
}

void gpsDiagProbe(UITask& ui) {
  ui.termLog(C_TERM_SYS, "gpsdiag: baud %lu%s", (unsigned long)(gpsBaudDetected() ? gpsBaudDetected() : GPS_BAUD_RATE),
             gpsBaudDetected() ? "" : " (not confirmed)");
  // 1) u-blox version poll
  Capture u;
  while (Serial1.available()) Serial1.read();
  ubxPoll(0x0A, 0x04);
  listen(u, 1200);
  if (u.ubx) {
    ui.termLog(C_TERM_SYS, "gpsdiag: u-blox answered MON-VER");
    logLong(ui, "  sw: ", u.sw);
    logLong(ui, "  hw: ", u.hw);
    if (u.mod[0]) logLong(ui, "  ", u.mod);
  } else {
    ui.termLog(C_TERM_SYS, "gpsdiag: no u-blox reply (%lu bytes heard)", (unsigned long)u.bytes);
  }
  // 2) CASIC firmware query
  Capture k;
  nmeaSend("PCAS06,0");
  listen(k, 1500);
  ui.termLog(C_TERM_SYS, "gpsdiag: after $PCAS06: %d TXT/PCAS line(s)", k.ntxt);
  for (int i = 0; i < k.ntxt; i++) logLong(ui, "  $", k.txt[i]);
  // 3) what the module sends
  char ids[80] = {0};
  for (int i = 0; i < u.nids; i++) { strcat(ids, u.ids[i]); strcat(ids, " "); }
  logLong(ui, "gpsdiag: sends ", ids[0] ? ids : "(nothing parsed)");
  for (int i = 0; i < u.ntxt; i++) logLong(ui, "  $", u.txt[i]);
}

#else
void gpsDiagProbe(UITask&) {}
#endif
