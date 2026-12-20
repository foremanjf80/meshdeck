# MeshDeck nightly (foremanjf80)

This fork is where MeshDeck roadmap features are built and tested before going to [MeshDeck OS](https://github.com/meshdeck-os/meshdeck) one pull request at a time. Every roadmap feature so far **has been merged**, so official MeshDeck is the build to use. This fork also publishes the **nightly**: official MeshDeck plus the work still on its way in.

- **Flash official MeshDeck (recommended):** [meshdeck-os.github.io/meshdeck](https://meshdeck-os.github.io/meshdeck/) (Chrome or Edge). **Upgrade** keeps your node, contacts and messages. It's rebuilt from MeshDeck's `main` on every merge, so it has every merged roadmap feature, now including Roadmap 2 Phase 1 (chat: colour emoji and reactions, chat filters, a text cursor and Reply, notification tones and quiet hours), Phase 2 (contact favourites, nicknames, sorting, QR sharing and clean-up; Sunlight and red Night themes; Large and Huge text), the trace route that comes back, Find my T-Deck (a loud alarm to find a misplaced T-Deck), and a Remote screen that no longer stalls typing.
- **Roadmap:** [what's built, what's next, and why](https://foremanjf80.github.io/meshdeck/roadmap/), with screenshots and the pull request for every item.
- **Next:** Phase 3, connections and mesh: region scopes, companion over USB and Wi-Fi with a changeable Bluetooth PIN, and an update check. After that, a proposed Phase 4, **Out in the field**, goes past catching up with the other T-Deck firmwares:
  - **Lost mode over the mesh:** a DM of your Find code word gets the T-Deck's GPS position back, with an "If found, contact..." message on the lock screen
  - a **check-in timer** for going out alone
  - **roll call** for groups
  - **send when heard:** DMs that wait until the person is back in range
  - **chat from your laptop's browser** over Wi-Fi

  Phase 4 isn't agreed with the maintainer yet; the [roadmap](https://foremanjf80.github.io/meshdeck/roadmap/) has the full list. Small ones become Phase 5.
- **Feature tour:** [where to find each feature and how to try it](https://foremanjf80.github.io/meshdeck/roadmap/tour/), and the [test plan](https://foremanjf80.github.io/meshdeck/testplan/) (52 checks, results go to [#29](https://github.com/meshdeck-os/meshdeck/issues/29)).
- **Nightly (bleeding edge):** [foremanjf80.github.io/meshdeck](https://foremanjf80.github.io/meshdeck/), currently `1.1.0_261219c-nightly`: official MeshDeck plus GPS serial speed auto-detect (sent as [#81](https://github.com/meshdeck-os/meshdeck/pull/81)). One build, without voice: for voice calls use the official flasher's voice (proof of concept) build; the Voice self-test is sent as [#82](https://github.com/meshdeck-os/meshdeck/pull/82). For testers; expect rough edges. Source: branch [`nightly`](https://github.com/foremanjf80/meshdeck/tree/nightly).

This fork's `main` follows MeshDeck's `main`; only this note is added. Ideas and bug reports are most useful as [issues on MeshDeck](https://github.com/meshdeck-os/meshdeck/issues).

---

# MeshDeck OS

Your own standalone MeshCore firmware for the **LilyGo T-Deck** — a free, open
alternative to MeshOS, built on the MIT-licensed [MeshCore](https://github.com/meshcore-dev/MeshCore)
stack. No licence fee, no serial number, fully yours to modify.

Works in **any region**: on first boot you set your node name and pick your region's MeshCore radio preset, including **USA / Canada (910.525 MHz)**, **EU/UK (869.618 MHz)**, Australia, New Zealand, EU 433 and more. Use a T-Deck made for your band (868 or 915 MHz). The default is *EU/UK (Narrow)*: 869.618 MHz / BW 62.5 / SF 8 / CR 8.

### Flash it in your browser

**One-click web flasher: https://meshdeck-os.github.io/meshdeck/**

Open that page in **Chrome or Edge**, plug the T-Deck in with a USB-C data cable, click **Flash MeshDeck** and pick the serial port. No install, nothing to build. (Full details and offline/command-line methods are in **FLASHING.md**.)

## Screenshots

Rendered at the T-Deck's native 320×240 display resolution.

<table>
<tr>
<td align="center"><img src="docs/screenshots/home.png" width="400"><br><sub><b>Home</b> — 12-app grid, clock, mesh bars</sub></td>
<td align="center"><img src="docs/screenshots/chat.png" width="400"><br><sub><b>Chat</b> — bubbles, channels, delivery ticks</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/map.png" width="400"><br><sub><b>Map</b> — offline vector map with live nodes</sub></td>
<td align="center"><img src="docs/screenshots/diagnostics.png" width="400"><br><sub><b>Radio diagnostics</b> — freq/SF/BW/CR, RSSI, packets</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/onboarding.png" width="400"><br><sub><b>First-boot onboarding</b> — pick a radio preset</sub></td>
<td align="center"><img src="docs/screenshots/heard.png" width="400"><br><sub><b>Heard / Discover</b> — recently seen stations</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/settings.png" width="400"><br><sub><b>Settings</b> — radio, display, GPS, adverts</sub></td>
<td align="center"><img src="docs/screenshots/sos.png" width="400"><br><sub><b>SOS beacon</b> — repeating location broadcast</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/trace.png" width="400"><br><sub><b>Trace route</b> — round trip, SNR for each hop</sub></td>
<td></td>
</tr>
</table>

## Features

**Chat**
- Speech-bubble chat UI at full 320x240 resolution, touch & trackball scrolling
- Tabbed channels + DM threads, colour-coded usernames
- Delivery reports (double ticks), send-failure marks, message timestamps
- Reply to a message (Message info `r`, or tap the bubble): starts your message with `@[Name]`, the MeshCore app's mention, and replies show a dim quote of the message they answer
- Tap a message containing a link to show it as a **QR code** for your phone
- Message box with a text cursor (trackball left/right) and a bytes-left counter that knows each chat's MeshCore limit
- Emoji rendering (smilies, heart, thumbs-up, fire...)
- Message history survives reboots (saved to flash)
- New-message popups, wake-on-message, alert tones with volume control
- One-tap quick canned messages ("On my way", "OK", "SOS"...) — click the empty compose bar; `e` in the list edits one

**Map**
- Built-in offline vector map - no tile files or SD card needed
- Worldwide coastlines + extra detail for UK/Europe, 285 city labels, 9 zoom levels
- Shows your contacts, repeaters (orange diamonds) and your own position live
- Pan with trackball or touch-drag, `+`/`-` zoom, `u` = UK view, `w` = world
- **SD map packs**: drop `.mdm` files in `/meshdeck-maps/` on an SD card for
  extra high-detail regions - a ready-made UK+Ireland pack is included in
  `sdcard/`, and `tools/gen_sdmap.py` builds packs for any region on Earth
- **NewMaps** (home tile): OSM street basemap from `.mdv` packs in the same
  SD folder. Swipe to pan, pinch / double-tap / `+` `-` to zoom, long-press a
  road for its name. Large regions split into overlapping `_00.mdv` files.
  Build packs with `tools/gen_newmap.py` (see **docs/NEWMAPS.md**)

**Mesh power tools**
- **Last heard** list: signal, RSSI, hops, age and distance of recent stations
- **Noise floor monitor**: realtime 80-second graph, min/max/avg, last-RX readout
- **Trace route** there and back, with per-hop SNR bars and repeater names
- **Repeater manager**: separate repeater list, login, one-key `stats` / `neighbors` / `advert` / `clock sync`
- **Full terminal**: every mesh event streams into a colour terminal; send DMs,
  channel messages, repeater CLI commands, change radio settings - also mirrored
  to USB serial so you can use it from a computer
- Home screen with big clock, mesh signal bars, battery and unread badge
- **Your own Home**: pick which apps sit on Home and in what order; every app is always in **All apps**

**Discovery, diagnostics & safety**
- **First-boot setup**: choose your node name, then pick a regional radio preset from a built-in list (EU/UK, US, AU, NZ and more) so you match your local mesh
- **Discover**: one tap sends a flood advert and jumps to the Heard list
- **Radio diagnostics**: live frequency / SF / bandwidth / coding rate, time since last packet, RSSI & SNR, and a received-packet counter — the fast way to check you're hearing other nodes
- **Auto-advert**: optional periodic advert (5/15/30/60 min) so nearby nodes keep discovering you hands-free
- **SOS beacon**: repeatedly broadcasts your location on the public channel until cancelled — won't arm without a GPS fix or a manual position set
- **GPS ready**: plug an external UART/Grove GPS module into the T-Deck and enable it in Settings → GPS for live position in adverts, the map and SOS

**Extras MeshOS doesn't have**
- **BLE companion mode still works** - pair the official MeshCore phone app any time (PIN 123456)
- Open source: every feature is editable C++
- Firmware update without a cable: from a browser over WiFi, or `firmware.bin` on the SD card (Settings → Update firmware)

## Layout

```
firmware/              the firmware source (drops into MeshCore's examples/)
  main.cpp             entry point
  MyMesh.cpp/.h        MeshCore companion core + MeshDeck event hooks
  ui/                  the MeshDeck UI (screens, drivers, map data)
  codec2/              Codec2 speech codec sources (LGPL-2.1; beta voice only)
platformio.local.ini   build environment (MeshDeck_TDeck_868 / _beta)
build.sh / flash.sh    one-command build + flash
webflasher/            your own browser-based flasher page (GitHub Pages)
sdcard/meshdeck-maps/  ready-made classic .mdm coastline packs (uk.mdm, ...)
.github/workflows/     cloud build + web flasher deploy (GitHub Actions)
tools/gen_mapdata.py   regenerates the built-in map from Natural Earth data
tools/gen_sdmap.py     builds classic SD map packs (.mdm) for any region
tools/gen_newmap.py    builds NewMaps OSM packs (.mdv) for any bbox
docs/NEWMAPS.md        how to generate, install, and use NewMaps packs
THIRD_PARTY.md         third-party licenses and notices
```

## Quick start

```
./build.sh     # compile (first run ~10 min)
./flash.sh     # flash over USB
```

Full beginner instructions, download-mode steps and a no-install cloud build
path are in **FLASHING.md**.

## Controls

| Input | Action |
|---|---|
| Trackball | move / scroll / pan |
| Trackball click | select / send |
| Trackball long-press | back |
| Keyboard | type; enter = send/confirm; backspace/delete edits text; backspace on empty = back |
| Shift + `$` (in chat) | clear the whole typed line (also: long-press -> Clear typed text) |
| Trackball left/right (in chat) | with text typed: move the text cursor; with an empty box: switch chats |
| Touch | tap = select, drag = scroll/pan, swipe right = back |
| Home screen keys 1-9 | quick-launch apps |
| Home `a` / **Apps** button | All apps: open any app; `h` or the right-hand button adds/removes it from Home |
| Home `e` / **Edit** button / long-press a tile | edit Home: hold + drag (or click to grab, trackball to move) to reorder; `h` / **Remove** takes an app off Home |

## Credits & licences

**MeshDeck application code** is **MIT** — see [LICENSE](LICENSE).

**Third-party software** (not re-licensed by MeshDeck):

| Component | License | Role |
|-----------|---------|------|
| [MeshCore](https://github.com/meshcore-dev/MeshCore) | MIT | Mesh stack (fetched at build time) |
| [Codec2](https://github.com/drowe67/codec2) | **LGPL-2.1** | Speech codec for **beta voice calls only** (`MESHDECK_BETA`); sources in `firmware/codec2/`, full text in `firmware/codec2/COPYING` |
| [Natural Earth](https://www.naturalearthdata.com/) | Public domain | Classic offline map data |
| [OpenStreetMap](https://www.openstreetmap.org/copyright) | ODbL | NewMaps `.mdv` street packs |
| [qrcodegen](https://github.com/nayuki/QR-Code-generator) | MIT | QR display |

Full notices and LGPL compliance notes: **[THIRD_PARTY.md](THIRD_PARTY.md)**.

Stable firmware builds do **not** include Codec2. Beta builds that enable voice
statically link Codec2; recipients get Codec2 source under LGPL-2.1 from this
repository and can rebuild the firmware from source.

MeshDeck is not affiliated with the MeshCore store or MeshOS; "MeshOS" is used
only to describe feature parity.
