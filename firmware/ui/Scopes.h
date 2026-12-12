#pragma once
/*
 * Flood region scopes (MeshCore "regions").
 *
 * A MeshCore flood packet can carry a transport code worked out from a region
 * name: key = first 16 bytes of sha256("#" + name), code = HMAC of the packet
 * with that key. Repeaters set up with region rules only pass on floods whose
 * code matches a region they serve, so a scoped message stays in that area.
 *
 *  - Default region: MeshCore's own NodePrefs default_scope_name/_key (the
 *    same setting the phone app reads and writes), used for every flood the
 *    node sends: DMs without a path, channel messages, flood adverts, ACKs.
 *  - Per channel: a channel can override it with another region, or with
 *    "none" (always unscoped). Chat actions > Region.
 *  - Known names: regions typed in Settings or learned from repeaters
 *    (Settings > Find regions asks them), to pick from.
 *
 * The per-channel choices and the known names are kept in /regions.cfg.
 */
#include <Arduino.h>
#include <helpers/ContactInfo.h>

class UITask;

namespace Scopes {

static const int NAME_LEN = 31;     // as NodePrefs.default_scope_name
static const int KNOWN_MAX = 8;
static const int CH_MAX = 16;

enum ChMode : uint8_t { CH_DEFAULT = 0, CH_NONE, CH_NAMED };

void load();

// A region name as typed or received: leading '#' and spaces dropped.
// false if empty, too long, private ('$') or has characters MeshCore refuses.
bool clean(const char* in, char* out, size_t sz);
void keyFor(const char* name, uint8_t key[16]);

// default region (MeshCore prefs); "" = none
const char* defaultName(UITask& ui);
void setDefault(UITask& ui, const char* name);   // "" or null = none; saves prefs
void stepDefault(UITask& ui, int dir);           // none / known names (Settings L/R)

int  knownCount();
const char* known(int i);
void addKnown(const char* name);                 // cleaned name; newest kept, oldest dropped

// channel key: hash of the channel secret (same as UITask::channelMuteKey)
uint32_t channelKey(const uint8_t* secret, size_t n);
ChMode channelMode(uint32_t ch_key, char* name_out, size_t sz);   // name only for CH_NAMED
// default -> none -> each known name -> default. false = list full.
bool stepChannel(uint32_t ch_key);
// for MyMesh: true + key (all zero = unscoped) if this channel has its own choice
bool channelScope(const uint8_t* secret, size_t n, uint8_t key[16]);

// Ask up to 3 repeater contacts which regions they serve; returns how many
// were asked. Replies come in through onReply().
int  ask(UITask& ui);
bool onReply(UITask& ui, const ContactInfo& from, uint32_t tag, const uint8_t* data, uint8_t len);

}  // namespace Scopes
