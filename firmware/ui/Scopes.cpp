#include "Scopes.h"
#include "UITask.h"
#include "../MyMesh.h"
#include <helpers/TxtDataHelpers.h>
#include <SPIFFS.h>
#include <string.h>

#define SCOPES_FILE  "/regions.cfg"
#define SCOPES_MAGIC 0x4D445231   // "MDR1"
#define ASK_MAX      3            // repeaters asked at once (MyMesh keeps 4 request tags)
#define ASK_WINDOW_MS 60000UL     // replies later than this are ignored

namespace Scopes {

struct ChEntry {
  uint32_t key;                   // channelKey() of the channel secret
  uint8_t  mode;                  // CH_NONE / CH_NAMED
  char     name[NAME_LEN];
};

static char     s_known[KNOWN_MAX][NAME_LEN];
static int      s_nknown = 0;
static ChEntry  s_ch[CH_MAX];
static int      s_nch = 0;
static uint32_t s_tags[ASK_MAX];
static uint32_t s_ask_at = 0;

static void save() {
  File f = SPIFFS.open(SCOPES_FILE, "w");
  if (!f) return;
  uint32_t magic = SCOPES_MAGIC;
  uint8_t nk = (uint8_t)s_nknown, nc = (uint8_t)s_nch;
  f.write((uint8_t*)&magic, 4);
  f.write(&nk, 1);
  f.write(&nc, 1);
  for (int i = 0; i < s_nknown; i++) f.write((uint8_t*)s_known[i], NAME_LEN);
  for (int i = 0; i < s_nch; i++) {
    f.write((uint8_t*)&s_ch[i].key, 4);
    f.write(&s_ch[i].mode, 1);
    f.write((uint8_t*)s_ch[i].name, NAME_LEN);
  }
  f.close();
}

void load() {
  s_nknown = 0;
  s_nch = 0;
  File f = SPIFFS.open(SCOPES_FILE, "r");
  if (!f) return;
  uint32_t magic = 0;
  uint8_t nk = 0, nc = 0;
  if (f.read((uint8_t*)&magic, 4) != 4 || magic != SCOPES_MAGIC ||
      f.read(&nk, 1) != 1 || f.read(&nc, 1) != 1) {
    f.close();
    return;
  }
  for (int i = 0; i < nk; i++) {
    char nm[NAME_LEN];
    if (f.read((uint8_t*)nm, NAME_LEN) != NAME_LEN) break;
    nm[NAME_LEN - 1] = 0;
    if (s_nknown < KNOWN_MAX && nm[0]) strcpy(s_known[s_nknown++], nm);
  }
  for (int i = 0; i < nc; i++) {
    ChEntry e;
    if (f.read((uint8_t*)&e.key, 4) != 4 || f.read(&e.mode, 1) != 1 ||
        f.read((uint8_t*)e.name, NAME_LEN) != NAME_LEN) break;
    e.name[NAME_LEN - 1] = 0;
    if (s_nch >= CH_MAX || !e.key) continue;
    if (e.mode == CH_NONE || (e.mode == CH_NAMED && e.name[0])) s_ch[s_nch++] = e;
  }
  f.close();
}

// ---------------------------------------------------------------- names

// Same characters MeshCore's RegionMap takes in a name (letters, digits, '-'
// and the ASCII punctuation from 'A' up), printable ASCII only.
static bool nameChar(char c) {
  return c == '-' || (c >= '0' && c <= '9') || (c >= 'A' && c <= '~');
}

bool clean(const char* in, char* out, size_t sz) {
  if (!out || sz == 0) return false;
  out[0] = 0;
  if (!in) return false;
  while (*in == ' ') in++;
  if (*in == '#') in++;
  size_t n = strlen(in);
  while (n && in[n - 1] == ' ') n--;
  if (n == 0 || n >= (size_t)NAME_LEN || n >= sz) return false;
  if (in[0] == '$') return false;        // private region: its key isn't derived from the name
  for (size_t i = 0; i < n; i++)
    if (!nameChar(in[i])) return false;
  memcpy(out, in, n);
  out[n] = 0;
  return true;
}

// As MeshCore's TransportKeyStore::getAutoKeyFor() for a hashtag region
// (worked out here each time: its cache is keyed by region id).
void keyFor(const char* name, uint8_t key[16]) {
  char tag[NAME_LEN + 2];
  snprintf(tag, sizeof(tag), "#%s", name ? name : "");
  uint8_t hash[32];
  mesh::Utils::sha256(hash, sizeof(hash), (const uint8_t*)tag, (int)strlen(tag));
  memcpy(key, hash, 16);
}

int knownCount() { return s_nknown; }
const char* known(int i) { return (i >= 0 && i < s_nknown) ? s_known[i] : ""; }

static int knownIndex(const char* name) {
  for (int i = 0; i < s_nknown; i++)
    if (strcmp(s_known[i], name) == 0) return i;
  return -1;
}

void addKnown(const char* name) {
  if (!name || !name[0] || knownIndex(name) >= 0) return;
  if (s_nknown >= KNOWN_MAX) {             // drop the oldest
    memmove(s_known[0], s_known[1], (size_t)(KNOWN_MAX - 1) * NAME_LEN);
    s_nknown = KNOWN_MAX - 1;
  }
  StrHelper::strncpy(s_known[s_nknown++], name, NAME_LEN);
  save();
}

// ---------------------------------------------------------------- default

const char* defaultName(UITask& ui) {
  if (!ui.prefs) return "";
  const char* n = ui.prefs->default_scope_name;
  return *n == '#' ? n + 1 : n;
}

void setDefault(UITask& ui, const char* name) {
  NodePrefs* p = ui.prefs;
  if (!p || !ui.mesh) return;
  char nm[NAME_LEN];
  if (!name || !name[0] || !clean(name, nm, sizeof(nm))) {
    memset(p->default_scope_name, 0, sizeof(p->default_scope_name));
    memset(p->default_scope_key, 0, sizeof(p->default_scope_key));
  } else {
    memset(p->default_scope_name, 0, sizeof(p->default_scope_name));
    strcpy(p->default_scope_name, nm);   // fits: clean() keeps it under NAME_LEN
    keyFor(nm, p->default_scope_key);
    addKnown(nm);
  }
  ui.mesh->savePrefs();
}

void stepDefault(UITask& ui, int dir) {
  char cur[NAME_LEN];
  int at = 0;                              // 0 = none, i+1 = known[i]
  if (clean(defaultName(ui), cur, sizeof(cur))) {
    addKnown(cur);                         // e.g. set from the phone app
    at = knownIndex(cur) + 1;
  }
  const int n = s_nknown + 1;
  at = (at + (dir < 0 ? n - 1 : 1)) % n;
  setDefault(ui, at ? s_known[at - 1] : "");
}

// ---------------------------------------------------------------- per channel

uint32_t channelKey(const uint8_t* secret, size_t n) {
  uint32_t h = 2166136261u;                // FNV-1a, as UITask::channelMuteKey
  for (size_t i = 0; i < n; i++) {
    h ^= secret[i];
    h *= 16777619u;
  }
  return h ? h : 1;
}

static int chIndex(uint32_t k) {
  for (int i = 0; i < s_nch; i++)
    if (s_ch[i].key == k) return i;
  return -1;
}

ChMode channelMode(uint32_t ch_key, char* name_out, size_t sz) {
  if (name_out && sz) name_out[0] = 0;
  int i = ch_key ? chIndex(ch_key) : -1;
  if (i < 0) return CH_DEFAULT;
  if (s_ch[i].mode == CH_NAMED && name_out && sz) StrHelper::strncpy(name_out, s_ch[i].name, sz);
  return (ChMode)s_ch[i].mode;
}

bool stepChannel(uint32_t ch_key) {
  if (!ch_key) return false;
  int i = chIndex(ch_key);
  // options: 0 = default, 1 = none, 2 + j = known[j]
  int at = 0;
  if (i >= 0 && s_ch[i].mode == CH_NONE) at = 1;
  else if (i >= 0) {
    addKnown(s_ch[i].name);
    at = 2 + knownIndex(s_ch[i].name);
  }
  at = (at + 1) % (2 + s_nknown);
  if (at == 0) {                           // back to default: drop the entry
    if (i >= 0) s_ch[i] = s_ch[--s_nch];
    save();
    return true;
  }
  if (i < 0) {
    if (s_nch >= CH_MAX) return false;
    i = s_nch++;
    s_ch[i].key = ch_key;
  }
  memset(s_ch[i].name, 0, sizeof(s_ch[i].name));
  if (at == 1) {
    s_ch[i].mode = CH_NONE;
  } else {
    s_ch[i].mode = CH_NAMED;
    StrHelper::strncpy(s_ch[i].name, s_known[at - 2], NAME_LEN);
  }
  save();
  return true;
}

bool channelScope(const uint8_t* secret, size_t n, uint8_t key[16]) {
  if (s_nch == 0 || !secret) return false;
  int i = chIndex(channelKey(secret, n));
  if (i < 0) return false;
  if (s_ch[i].mode == CH_NAMED) keyFor(s_ch[i].name, key);
  else memset(key, 0, 16);
  return true;
}

// ---------------------------------------------------------------- learn from repeaters

int ask(UITask& ui) {
  if (!ui.mesh) return 0;
  // best repeaters first: a known path with the fewest hops, then (no path,
  // asked zero-hop) the most recently updated
  int best[ASK_MAX];
  uint32_t score[ASK_MAX];
  int nb = 0;
  const int n = ui.mesh->getNumContacts();
  for (int i = 0; i < n; i++) {
    ContactInfo ct;
    if (!ui.mesh->getContactByIdx(i, ct) || ct.type != ADV_TYPE_REPEATER) continue;
    const uint32_t hops = ct.out_path_len == OUT_PATH_UNKNOWN ? 64 : (ct.out_path_len & 63);
    // lower is better: hops in the top bits, then age (newer lastmod = smaller)
    const uint32_t sc = (hops << 24) | ((0xFFFFFFFFu - ct.lastmod) >> 8);
    int pos = nb;
    while (pos > 0 && sc < score[pos - 1]) pos--;
    if (pos >= ASK_MAX) continue;
    for (int j = (nb < ASK_MAX ? nb : ASK_MAX - 1); j > pos; j--) {
      best[j] = best[j - 1];
      score[j] = score[j - 1];
    }
    best[pos] = i;
    score[pos] = sc;
    if (nb < ASK_MAX) nb++;
  }
  memset(s_tags, 0, sizeof(s_tags));
  int asked = 0;
  for (int k = 0; k < nb; k++) {
    ContactInfo ct;
    if (!ui.mesh->getContactByIdx(best[k], ct)) continue;
    uint32_t est = 0;
    uint32_t tag = ui.mesh->sendRegionsRequest(ct, est);
    if (tag) {
      s_tags[asked++] = tag;
      ui.termLog(C_TERM_TX, "regions? -> %s", ct.name);
    }
  }
  s_ask_at = millis() | 1;
  return asked;
}

bool onReply(UITask& ui, const ContactInfo& from, uint32_t tag, const uint8_t* data, uint8_t len) {
  if (!tag || !s_ask_at) return false;
  int t = -1;
  for (int i = 0; i < ASK_MAX; i++)
    if (s_tags[i] == tag) t = i;
  if (t < 0) return false;
  s_tags[t] = 0;
  if (millis() - s_ask_at > ASK_WINDOW_MS) return true;

  // reply body: their clock (4 bytes), then "name,name,..." ("*" = wildcard)
  char list[180];
  int n = len > 4 ? len - 4 : 0;
  if (n >= (int)sizeof(list)) n = (int)sizeof(list) - 1;
  if (n > 0) memcpy(list, data + 4, n);
  list[n] = 0;
  sanitizeAscii(list);

  char who[16];
  ellipsize(who, sizeof(who), from.name[0] ? from.name : "repeater");
  ui.termLog(C_TERM_RX, "regions from %s: %s", who, list[0] ? list : "(none)");

  char shown[48] = "";
  int got = 0;
  for (char* p = list; p && *p;) {
    char* comma = strchr(p, ',');
    if (comma) *comma = 0;
    char nm[NAME_LEN];
    if (strcmp(p, "*") != 0 && clean(p, nm, sizeof(nm))) {
      addKnown(nm);
      size_t L = strlen(shown);
      if (L + strlen(nm) + 2 < sizeof(shown)) {
        snprintf(shown + L, sizeof(shown) - L, "%s%s", got ? ", " : "", nm);
      }
      got++;
    }
    p = comma ? comma + 1 : nullptr;
  }

  char msg[72];
  if (got) snprintf(msg, sizeof(msg), "%s: %s", who, shown);
  else snprintf(msg, sizeof(msg), "%s: no named regions", who);
  ui.toast(msg, got ? C_GREEN : C_FG_DIM);
  return true;
}

}  // namespace Scopes
