# MeshDeck roadmap preview (foremanjf80)

This fork carries a **preview build** of [MeshDeck OS](https://github.com/meshdeck-os/meshdeck) for the LilyGo T-Deck. It has features that are built and tested here and offered to MeshDeck one pull request at a time. It isn't a separate project: the maintainer decides what goes in, and MeshDeck stays MIT.

- **Flash it in your browser:** [foremanjf80.github.io/meshdeck](https://foremanjf80.github.io/meshdeck/) (Chrome or Edge). **Upgrade** keeps your node, contacts and messages.
- **With voice:** the same preview as a beta build, with push-to-talk calls and a Voice self-test: [foremanjf80.github.io/meshdeck/#beta](https://foremanjf80.github.io/meshdeck/#beta).
- **Roadmap:** [what's built, what's next, and why](https://foremanjf80.github.io/meshdeck/roadmap/), with screenshots and the status of every item.
- **Feature tour:** [where to find each feature and how to try it](https://foremanjf80.github.io/meshdeck/roadmap/tour/), with a checklist you can paste back as a comment.
- **Official release:** [meshdeck-os.github.io/meshdeck](https://meshdeck-os.github.io/meshdeck/). Flash it any time to go back, without erasing.

Current preview build: **1.0.0_261208d**, from branch [`roadmap-preview`](https://github.com/foremanjf80/meshdeck/tree/roadmap-preview). Screenshots are from a T-Deck Plus; names and positions are replaced with made-up ones.

## Merged into MeshDeck

These are in MeshDeck's `main` and on the official flasher:

- **SOS you can't send by accident:** only the big Start SOS button starts it, on the channel you choose ([#37](https://github.com/meshdeck-os/meshdeck/pull/37)).
- **Message route in chat:** long-press a message for its hops, signal and the repeaters it came through ([#38](https://github.com/meshdeck-os/meshdeck/pull/38)).
- **Map menu and GPS Info:** satellites, fix, and set your position by panning the map ([#31](https://github.com/meshdeck-os/meshdeck/pull/31)).
- **DMs over many hops** wait 30 s for the reply before showing ✗ ([#42](https://github.com/meshdeck-os/meshdeck/pull/42)).
- **Fixes:** Power saver and Large chat text survive a reboot, with a SAVER label ([#30](https://github.com/meshdeck-os/meshdeck/pull/30)); toasts keep their last letters ([#34](https://github.com/meshdeck-os/meshdeck/pull/34)); no "ghost" map labels ([#36](https://github.com/meshdeck-os/meshdeck/pull/36)); a note for contributors that PRs leave the version number to the maintainer ([#43](https://github.com/meshdeck-os/meshdeck/pull/43)).

## Waiting for review

| Pull request | What |
|---|---|
| [#39](https://github.com/meshdeck-os/meshdeck/pull/39) | Even screen brightness steps, and a Keyboard light setting |
| [#40](https://github.com/meshdeck-os/meshdeck/pull/40) | Map pins: drop, name, list by distance, share |
| [#41](https://github.com/meshdeck-os/meshdeck/pull/41) | SOS for a map pin |
| [#32](https://github.com/meshdeck-os/meshdeck/pull/32) | Home: All apps list, Home as favourites, touch editing |
| [#47](https://github.com/meshdeck-os/meshdeck/pull/47) | Repeater scan: every repeater in direct range, with the signal both ways |
| [#48](https://github.com/meshdeck-os/meshdeck/pull/48) | Trails: record a GPS track as GPX and see it on both maps |
| [#49](https://github.com/meshdeck-os/meshdeck/pull/49) | Named time zones with daylight saving |
| [#50](https://github.com/meshdeck-os/meshdeck/pull/50) | Files: browse, measure and delete on the SD card, on the device and from a browser |

<img src="https://foremanjf80.github.io/meshdeck/img/01-map-pins.png" width="380" alt="Map pins"> <img src="https://foremanjf80.github.io/meshdeck/img/07-all-apps.png" width="380" alt="All apps list">

## Next: the roadmap

On [#29](https://github.com/meshdeck-os/meshdeck/issues/29) the maintainer picked three to come first: **repeater scan**, **clearer delivery status** and **battery time left**, plus **GPS power saving** for [#14](https://github.com/meshdeck-os/meshdeck/issues/14). Repeater scan is open as [#47](https://github.com/meshdeck-os/meshdeck/pull/47), trails as [#48](https://github.com/meshdeck-os/meshdeck/pull/48), named time zones as [#49](https://github.com/meshdeck-os/meshdeck/pull/49) and a Files app for the SD card as [#50](https://github.com/meshdeck-os/meshdeck/pull/50); the rest go in one PR at a time as the queue clears. The preview build already has these and more, all tested on a T-Deck Plus unless marked:

- **Mesh tools:** repeater scan (signal both ways), repeater admin tabs (status, neighbours, actions), telemetry, traffic log, Noise statistics.
- **Chat:** delivery status with resend (mostly tested), open at the first unread message, mute and block, DM retries, delete a chat, copy, paste and resend.
- **Device:** battery time left with a Battery screen, lock screen with optional PIN, Quick panel, named time zones, Home letter shortcuts, a Files app for the SD card (on the device and from a browser), firmware updates over Wi-Fi without a cable, touch in Settings and the radio picker, safer saves, SD backup (restore not yet tested).
- **Outdoors:** trails (GPX), coverage logging, GPS power saving that wakes the GPS every 5–60 minutes for a fix.
- **Being tested:** incoming SOS alert, optional MECP SOS format, auto-stop and Drill mode.

<img src="https://foremanjf80.github.io/meshdeck/roadmap/img/shots/repeater-scan.png" width="380" alt="Repeater scan"> <img src="https://foremanjf80.github.io/meshdeck/roadmap/img/shots/lock-screen.png" width="380" alt="Lock screen">
<img src="https://foremanjf80.github.io/meshdeck/roadmap/img/shots/battery-charging.png" width="380" alt="Battery screen"> <img src="https://foremanjf80.github.io/meshdeck/roadmap/img/shots/quick-panel.png" width="380" alt="Quick panel">

Everything is written from scratch for MeshDeck: no code from GPL firmwares, and every new option is off until you turn it on. Details are on the [roadmap](https://foremanjf80.github.io/meshdeck/roadmap/).

## Feedback

Comment on the [overview issue (#29)](https://github.com/meshdeck-os/meshdeck/issues/29) or on the pull request for the feature. Bugs, ideas and "this confused me" are all welcome.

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
