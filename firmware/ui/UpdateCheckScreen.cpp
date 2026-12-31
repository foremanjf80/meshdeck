#include "AllScreens.h"
#include "UpdateCheck.h"
#include "Theme.h"
#include <time.h>

/*
 * Settings > Check for update. Opening it checks the chosen channel (Settings
 * > Update channel) on the official web flasher. If the build there isn't
 * this one: when it was published, its size, and Install / Not now, with Not
 * now picked. Nothing is downloaded until Install is chosen. While it
 * downloads, Back stops it and nothing changes. See UpdateCheck.cpp.
 */

using namespace UpdCheck;

#define UC_BTN_Y   (SCREEN_H - 46)
#define UC_BTN_H   22
#define UC_BTN_W   120
#define UC_BTN0_X  24
#define UC_BTN1_X  (SCREEN_W - 24 - UC_BTN_W)

static bool isBackKey(uint8_t k) { return k == 0x1B || k == 0x08 || k == 0x7F || k == '`'; }

static void fmtSize(char* out, size_t n, uint32_t b) {
  if (b < 1024 * 1024) snprintf(out, n, "%u KB", (unsigned)((b + 512) / 1024));
  else snprintf(out, n, "%.1f MB", b / (1024.0 * 1024.0));
}

// published time, in the device's time zone
static void fmtWhen(UITask& ui, char* out, size_t n, uint32_t utc) {
  if (!utc) { snprintf(out, n, "date unknown"); return; }
  time_t t = (time_t)utc + ui.utcOffsetAt(utc);
  struct tm tm;
  gmtime_r(&t, &tm);
  strftime(out, n, "%d %b %Y %H:%M", &tm);
}

// text wrapped at spaces, up to max_lines lines; returns the next y
static int drawWrapped(GFXcanvas16& c, int x, int y, const char* p, uint16_t col, int max_lines) {
  const size_t W = (SCREEN_W - x - 6) / 6;
  char ln[64];
  c.setTextColor(col);
  for (int i = 0; *p && i < max_lines; i++, y += 11) {
    size_t n = strlen(p);
    if (n > W) {
      n = W;
      while (n > W / 2 && p[n] != ' ') n--;
      if (p[n] != ' ') n = W;
    }
    if (n >= sizeof(ln)) n = sizeof(ln) - 1;
    memcpy(ln, p, n);
    ln[n] = 0;
    c.setCursor(x, y);
    c.print(ln);
    p += n;
    while (*p == ' ') p++;
  }
  return y;
}

bool UpdateCheckScreen::choosing() const {
  const InstState is = installState();
  return checkState() == CK_NEW && (is == IN_IDLE || is == IN_FAIL);
}

void UpdateCheckScreen::enter() {
  _btn = 1;
  _armed = false;
  if (installState() != IN_DONE) requestCheck();
}

void UpdateCheckScreen::leave() {
  if (installState() == IN_RUN) {
    installCancel("Stopped - nothing installed");
    ui.toast("Update stopped - nothing installed", C_YELLOW);
  }
}

void UpdateCheckScreen::install() {
  _armed = false;
  if (const char* e = installStart(ui)) ui.toast(e, C_RED);
  ui.requestDraw();
}

bool UpdateCheckScreen::key(uint8_t k) {
  const InstState is = installState();
  if (is == IN_DONE) return true;
  if (is == IN_RUN) {                           // downloading: only Back (stop)
    if (isBackKey(k)) installCancel("Stopped - nothing installed");
    return true;
  }
  if (choosing()) {
    if (k == 0x0D) {
      if (_btn == 0) install(); else ui.back();
      return true;
    }
    if (k == 'i' || k == 'I') { _btn = 0; return true; }   // picks Install; enter confirms
    if (k == 'n' || k == 'N') { ui.back(); return true; }
    return false;                               // Back = not now
  }
  if ((k == 0x0D || k == 'c' || k == 'C') && checkState() != CK_WAIT) { requestCheck(); return true; }
  return false;
}

bool UpdateCheckScreen::nav(NavEvent e) {
  const InstState is = installState();
  if (is == IN_DONE) return true;
  if (is == IN_RUN) {
    if (e == NAV_BACK || e == NAV_LEFT) installCancel("Stopped - nothing installed");
    return true;
  }
  if (choosing()) {
    switch (e) {
      case NAV_LEFT: case NAV_RIGHT: case NAV_UP: case NAV_DOWN:
        _btn ^= 1;
        _armed = false;
        return true;
      case NAV_SELECT: return key(0x0D);
      default: return false;
    }
  }
  if (e == NAV_SELECT) return key(0x0D);
  return false;
}

// a tap on a button picks it; a second tap on Install installs, Not now acts at once
bool UpdateCheckScreen::touch(const TouchEvent& e) {
  if (e.kind != TouchEvent::TAP) return false;
  if (!choosing()) return installState() == IN_RUN || installState() == IN_DONE;
  if (e.y < UC_BTN_Y - 4 || e.y > UC_BTN_Y + UC_BTN_H + 4) return true;
  int b = -1;
  if (e.x >= UC_BTN0_X && e.x < UC_BTN0_X + UC_BTN_W) b = 0;
  if (e.x >= UC_BTN1_X && e.x < UC_BTN1_X + UC_BTN_W) b = 1;
  if (b < 0) return true;
  if (b == 1) { ui.back(); return true; }
  if (_btn == 0 && _armed) { install(); return true; }
  _btn = 0;
  _armed = true;
  return true;
}

// ---------------------------------------------------------------- drawing

void UpdateCheckScreen::draw() {
  GFXcanvas16& c = ui.cv();
  c.fillScreen(C_BG);
  const InstState is = installState();
  ui.drawStatusBar(is == IN_RUN || is == IN_DONE ? "Updating" : "Check for update");
  c.setTextSize(1);
  char line[96], a[16], b[16], when[24];
  int y = STATUS_H + 6;

  c.setTextColor(C_FG_DIM);
  c.setCursor(8, y);
  c.print("This device: ");
  c.setTextColor(C_FG);
  snprintf(line, sizeof(line), "MeshDeck %s", MESHDECK_VERSION);
  c.print(line);
  y += 12;
  snprintf(line, sizeof(line), "%s build. Checking: %s channel", buildIsBeta() ? "Beta" : "Stable",
           channelName(channel()));
  c.setTextColor(C_FG_FAINT);
  c.setCursor(8, y);
  c.print(line);
  y += 14;
  c.drawFastHLine(4, y, SCREEN_W - 8, C_BG_RAISED);
  y += 10;

  const Remote& r = remote();

  if (is == IN_DONE) {
    c.setTextSize(2);
    c.setTextColor(C_GREEN);
    c.setCursor(10, y);
    c.print("Installed");
    c.setTextSize(1);
    y += 26;
    snprintf(line, sizeof(line), "MeshDeck %s", installVersion());
    c.setTextColor(C_FG);
    c.setCursor(10, y);
    c.print(line);
    y += 18;
    y = drawWrapped(c, 10, y, "Restarting... If the new build doesn't start, the T-Deck goes back to this one by itself.",
                    C_FG_DIM, 3);
    return;
  }

  if (is == IN_RUN) {
    c.setTextSize(2);
    c.setTextColor(C_ACCENT);
    c.setCursor(10, y);
    snprintf(line, sizeof(line), "%s build", channelName(r.chan));
    c.print(line);
    c.setTextSize(1);
    y += 24;
    c.setTextColor(C_FG_DIM);
    c.setCursor(10, y);
    c.print("Version: ");
    c.setTextColor(installVersion()[0] ? C_FG : C_FG_FAINT);
    c.print(installVersion()[0] ? installVersion() : "(not found yet)");
    y += 16;
    const uint32_t have = installHave(), total = installTotal();
    const int bx = 10, bw = SCREEN_W - 20, bh = 14;
    c.drawRoundRect(bx, y, bw, bh, 4, C_BG_RAISED);
    if (have && total) c.fillRoundRect(bx + 2, y + 2, (int)((uint64_t)(bw - 4) * have / total), bh - 4, 3, C_ACCENT);
    y += bh + 8;
    fmtSize(a, sizeof(a), have);
    fmtSize(b, sizeof(b), total);
    snprintf(line, sizeof(line), "%s of %s (%u%%)", a, b, total ? (unsigned)((uint64_t)have * 100 / total) : 0u);
    c.setTextColor(C_FG);
    c.setCursor(10, y);
    c.print(line);
    drawWrapped(c, 10, SCREEN_H - 40, "Back stops it. Until it's all in and checked, this version stays.", C_FG_DIM, 2);
    c.setTextColor(C_FG_FAINT);
    c.setCursor(8, SCREEN_H - 11);
    c.print("back=stop");
    return;
  }

  const CheckState ck = checkState();
  const char* hint = "enter=check again  back=close";
  if (ck == CK_WAIT || ck == CK_NONE) {
    c.setTextSize(2);
    c.setTextColor(C_ACCENT);
    c.setCursor(10, y);
    c.print("Checking...");
    c.setTextSize(1);
    y += 26;
    snprintf(line, sizeof(line), "Looking at the %s build on the web flasher", channelName(channel()));
    drawWrapped(c, 10, y, line, C_FG_DIM, 2);
    hint = "back=close";
  } else if (ck == CK_FAIL) {
    c.setTextSize(2);
    c.setTextColor(C_RED);
    c.setCursor(10, y);
    c.print("Check failed");
    c.setTextSize(1);
    y += 26;
    drawWrapped(c, 10, y, checkError(), C_FG, 4);
    hint = "enter=try again  back=close";
  } else if (ck == CK_SAME) {
    c.setTextSize(2);
    c.setTextColor(C_GREEN);
    c.setCursor(10, y);
    c.print("Up to date");
    c.setTextSize(1);
    y += 26;
    if (r.ver[0]) snprintf(line, sizeof(line), "This is the %s build on the flasher (%s).", channelName(r.chan), r.ver);
    else snprintf(line, sizeof(line), "This is the %s build on the flasher.", channelName(r.chan));
    c.setTextColor(C_FG);
    c.setCursor(10, y);
    c.print(line);
    y += 12;
    fmtWhen(ui, when, sizeof(when), r.published);
    snprintf(line, sizeof(line), "Published %s", when);
    c.setTextColor(C_FG_DIM);
    c.setCursor(10, y);
    c.print(line);
  } else {                                      // CK_NEW
    const bool other_chan = (r.chan == CH_BETA) != buildIsBeta();
    char head[40];
    bool older = false;                         // offering something older than this build
    if (other_chan) snprintf(head, sizeof(head), "%s build available", r.chan == CH_BETA ? "Beta" : "Stable");
    else if (r.rel > 0) snprintf(head, sizeof(head), "New release %s", r.ver);
    else if (r.rel == -1) { snprintf(head, sizeof(head), "Older release %s", r.ver); older = true; }
    else if (r.rel == 0) {                      // same release number, another build of it
      snprintf(head, sizeof(head), "%s build of %s", r.newer > 0 ? "Newer" : r.newer < 0 ? "Older" : "Other", r.ver);
      older = r.newer < 0;
    } else {
      snprintf(head, sizeof(head), "%s", r.newer > 0 ? "New build available" : r.newer < 0 ? "Older build on flasher"
                                                                             : "Other build available");
      older = r.newer < 0;
    }
    c.setTextSize((int)strlen(head) * 12 <= SCREEN_W - 20 ? 2 : 1);
    c.setTextColor(older ? C_YELLOW : C_CYAN);
    c.setCursor(10, y);
    c.print(head);
    c.setTextSize(1);
    y += 24;
    fmtWhen(ui, when, sizeof(when), r.published);
    fmtSize(a, sizeof(a), r.size);
    snprintf(line, sizeof(line), "%s: published %s, %s", channelName(r.chan), when, a);
    c.setTextColor(C_FG);
    c.setCursor(10, y);
    c.print(line);
    y += 14;
    if (older && r.rel == -1)
      y = drawWrapped(c, 10, y, "It's an older release than this build.", C_YELLOW, 1);
    else if (older)
      y = drawWrapped(c, 10, y, "It was published before this build was made.", C_YELLOW, 1);
    y = drawWrapped(c, 10, y, "Settings, contacts and messages are kept. If it doesn't start, the T-Deck goes back to this one.",
                    C_FG_DIM, 3);
    if (installState() == IN_FAIL) drawWrapped(c, 10, y + 2, installError(), C_RED, 2);

    for (int i = 0; i < 2; i++) {
      const int bx = i ? UC_BTN1_X : UC_BTN0_X;
      const bool sel = _btn == i;
      c.fillRoundRect(bx, UC_BTN_Y, UC_BTN_W, UC_BTN_H, 5, sel ? (i ? C_BG_RAISED : C_ACCENT_DK) : C_BG_ALT);
      c.drawRoundRect(bx, UC_BTN_Y, UC_BTN_W, UC_BTN_H, 5, sel ? C_ACCENT : C_FG_FAINT);
      const char* label = i ? "Not now" : (sel && _armed ? "Tap to install" : "Install");
      c.setTextColor(sel ? C_FG : C_FG_DIM);
      c.setCursor(bx + (UC_BTN_W - (int)strlen(label) * 6) / 2, UC_BTN_Y + 7);
      c.print(label);
    }
    hint = "L/R=choose  enter=OK  back=not now";
  }

  c.setTextColor(C_FG_FAINT);
  c.setCursor(8, SCREEN_H - 11);
  c.print(hint);
}
