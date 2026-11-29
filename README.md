# MeshDeck test build (foremanjf80)

This fork carries a **test build** of [MeshDeck OS](https://github.com/meshdeck-os/meshdeck) for the LilyGo T-Deck, with features and fixes that are submitted upstream and waiting for review. Everything here is offered back to MeshDeck as pull requests; nothing is a separate project.

**Flash it in your browser:** **[foremanjf80.github.io/meshdeck](https://foremanjf80.github.io/meshdeck/)** (Chrome or Edge). "Flash test build" keeps your node, contacts and messages.
**Official release:** [meshdeck-os.github.io/meshdeck](https://meshdeck-os.github.io/meshdeck/). Flash it any time to go back, without erasing.

Current test build: **1.0.0_261128j** (branch [`combined-all`](https://github.com/foremanjf80/meshdeck/tree/combined-all)). Screenshots are from my T-Deck; my own node, Wi-Fi and private channel names, coordinates and distances are blanked.

## What you get

### SOS you can't send by accident ([#37](https://github.com/meshdeck-os/meshdeck/pull/37))
Only the big **Start SOS** button starts the beacon; a stray tap does nothing. Choose the channel (Public is marked) and see the exact message before sending. With map pins, you can also send an SOS **for a pin** instead of your own position ([#41](https://github.com/meshdeck-os/meshdeck/pull/41)): handy indoors, without GPS, or to report someone else's emergency.

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/sosfix/form.png" width="380" alt="SOS screen with Send to and Start SOS"> <img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/sos/sos-form.png" width="380" alt="SOS for a map pin">

### Map pins ([#40](https://github.com/meshdeck-os/meshdeck/pull/40))
Drop a pin from the map menu or with a long-press, name it, pick a type (pin, camp, trailhead, repeater). Pins show on both maps, and the Pins list sorts them by distance. Share a pin to a channel, set it as your position, or send an SOS for it. Saved in flash and mirrored to the SD card (`/meshdeck/waypoints.csv`).

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pins/pins-on-map.png" width="380" alt="Pins on the map"> <img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pins/pin-list.png" width="380" alt="Pins list">

### See how a message reached you ([#38](https://github.com/meshdeck-os/meshdeck/pull/38))
Long-press a chat message to see its hops, signal and **the repeaters it came through**, with names where they match your contacts. Save the sender as a contact and trace the route from the same card. Hop counts in chat no longer show "?".

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/msginfo/route.png" width="380" alt="Message info listing 11 repeaters">

### Map menu and GPS Info ([#31](https://github.com/meshdeck-os/meshdeck/pull/31))
A menu on both maps: GPS Info (fix, satellites, altitude, where your position comes from), Center on me, and **set your position by panning the map**. It survives a reboot.

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pr31/map-menu.png" width="380" alt="Map menu"> <img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pr31/gps-fix.png" width="380" alt="GPS Info with a live fix">

### Your own Home screen ([#32](https://github.com/meshdeck-os/meshdeck/pull/32))
Home gets **Edit** and **Apps** buttons: Apps opens the **All apps** list, Home holds your favourites, and Edit lets you add, remove and drag tiles to reorder by touch.

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pr32/home.png" width="380" alt="Home screen with Edit and Apps buttons"> <img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pr32/all-apps.png" width="380" alt="All apps list"> <img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/pr32/home-edit.png" width="380" alt="Edit Home">

### Keyboard light in Settings ([#39](https://github.com/meshdeck-os/meshdeck/pull/39))
Settings → **Keyboard light**: off, 25, 50, 75 or 100%. It comes back after a restart, goes off while the screen sleeps, and Alt+B still toggles it at your level.

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/kbdlight/settings.png" width="380" alt="Settings with Keyboard light">

### Fixes
- **DMs over many hops no longer show ✗ after 4 seconds**: a DM with no known route now waits 30 s for its reply, so it isn't marked failed while still on its way ([#42](https://github.com/meshdeck-os/meshdeck/pull/42)).
- **Power saver and Large chat text now survive a reboot**, and a "SAVER" label shows when Power saver is on ([#30](https://github.com/meshdeck-os/meshdeck/pull/30)).
- **Toasts keep their last letters**: "Cancelled" no longer shows as "Cancel..." ([#34](https://github.com/meshdeck-os/meshdeck/pull/34)).
- **No more "ghost" labels** on the left of the map when many repeaters are in view ([#36](https://github.com/meshdeck-os/meshdeck/pull/36)):

<img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/bugs/ghost-local.jpg" width="380" alt="Ghost labels before the fix"> <img src="https://raw.githubusercontent.com/foremanjf80/meshdeck/screenshots/bugs/wrap-after.png" width="380" alt="Map after the fix">

## Feedback
Comment on the [overview issue (#29)](https://github.com/meshdeck-os/meshdeck/issues/29) or on the pull request for the feature. Bugs, ideas and "this confused me" are all welcome.

## Status upstream
| Pull request | What | Status |
|---|---|---|
| [#37](https://github.com/meshdeck-os/meshdeck/pull/37) | SOS: Start button only, choose the channel | **merged** |
| [#38](https://github.com/meshdeck-os/meshdeck/pull/38) | Message hops, signal and route in chat | in review |
| [#30](https://github.com/meshdeck-os/meshdeck/pull/30) | Settings persist; SAVER label | in review |
| [#31](https://github.com/meshdeck-os/meshdeck/pull/31) | Map menu, GPS Info, set position on the map | in review |
| [#32](https://github.com/meshdeck-os/meshdeck/pull/32) | All apps, Home favourites, touch editing | in review |
| [#39](https://github.com/meshdeck-os/meshdeck/pull/39) | Settings → Keyboard light, Alt+B still works | in review |
| [#34](https://github.com/meshdeck-os/meshdeck/pull/34) / [#36](https://github.com/meshdeck-os/meshdeck/pull/36) | Toast and map-label fixes | in review |
| [#40](https://github.com/meshdeck-os/meshdeck/pull/40) / [#41](https://github.com/meshdeck-os/meshdeck/pull/41) | Map pins; SOS from a pin ([#25](https://github.com/meshdeck-os/meshdeck/issues/25) phases 2 and 3) | in review |
| [#42](https://github.com/meshdeck-os/meshdeck/pull/42) | Flood DMs wait 30 s before showing ✗ | in review |
| [#43](https://github.com/meshdeck-os/meshdeck/pull/43) | AGENTS.md: PRs leave the version number to the maintainer (docs only) | in review |

---

*Everything below is the original MeshDeck README.*

# MeshDeck OS

Your own standalone MeshCore firmware for the **LilyGo T-Deck** — a free, open
alternative to MeshOS, built on the MIT-licensed [MeshCore](https://github.com/meshcore-dev/MeshCore)
stack. No licence fee, no serial number, fully yours to modify.

Default preset is **868 MHz UK/EU** (MeshCore *EU/UK (Narrow)* — 869.618 MHz / BW 62.5 / SF 8 / CR 8), and a first-boot picker lets you set your node name and choose any regional preset.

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
</table>

## Features

**Chat**
- Speech-bubble chat UI at full 320x240 resolution, touch & trackball scrolling
- Tabbed channels + DM threads, colour-coded usernames
- Delivery reports (double ticks), send-failure marks, message timestamps
- Tap a message to quote-reply; tap a message containing a link to show it as a **QR code** for your phone
- Emoji rendering (smilies, heart, thumbs-up, fire...)
- Message history survives reboots (saved to flash)
- New-message popups, wake-on-message, alert tones with volume control
- One-tap quick canned messages ("On my way", "OK", "SOS"...) — click the empty compose bar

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
- **Trace route** with per-hop SNR bars
- **Repeater manager**: separate repeater list, login, one-key `stats` / `neighbors` / `advert` / `clock sync`
- **Full terminal**: every mesh event streams into a colour terminal; send DMs,
  channel messages, repeater CLI commands, change radio settings - also mirrored
  to USB serial so you can use it from a computer
- Home screen with big clock, mesh signal bars, battery and unread badge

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
- Firmware update from SD card (`firmware.bin` on card → Settings → Update)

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
| Touch | tap = select, drag = scroll/pan, swipe right = back |
| Home screen keys 1-9 | quick-launch apps |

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
