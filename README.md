# ESPHome component for iDotMatrix LED matrices

An [ESPHome](https://esphome.io) external component that drives **iDotMatrix** BLE LED matrix
panels (the boards controlled by the *iDotMatrix* app, BLE name starting with `IDM-`) — 16x16,
32x32 and 64x64 displays — from an ESP32 without the vendor app and without cloud.

The ESP32 connects to the panel over Bluetooth Low Energy and uploads scrolling text with a
colour, a text mode (marquee, blinking, fading, …) and a speed. No modification of the
display is needed; the display keeps doing the scrolling itself.

- Component name: `idotmatrix` (`components/idotmatrix`)
- Repository: `tilllt/ESPHome-component-idotmatrix`
- Minimum ESPHome version: 2026.12.0 (tested with 2026.12.1, ESP-IDF framework)
- License: CC-BY-NC-SA 4.0 (see `LICENSE-CC-BY-NC-SA-4.0.md`)

## Provenance

This project started as a **fork of
[DonKracho/ESPHome-component-iPixel-ble](https://github.com/DonKracho/ESPHome-component-iPixel-ble)**
(CC-BY-NC-SA 4.0). DonKracho's component emulates the *iPixel Color* app for iPixel boards;
iDotMatrix panels share the same GATT transport (service `0x00FA`, write characteristic
`0xFA02`, notify characteristic `0xFA03`) but speak a different command protocol. This fork
therefore replaces the iPixel protocol implementation with an iDotMatrix one and keeps:

- the BLE connection skeleton (`BLEClientNode`, service/characteristic lookup, notify
  registration) and the ESPHome entity layout (number / switch / light platforms),
- the MIT-licensed CRC32 library by [Erriez](https://github.com/Erriez/ErriezCRC32)
  (`ErriezCRC32.c` / `.h`),
- the repo layout and the idea of driving a BLE LED matrix straight from ESPHome.

The iPixel component itself (`ipixel_ble`), its example configurations and its documentation
were removed in this fork; they remain available in the upstream repository and in this
repository's git history (commits before "Add idotmatrix component").

**Written with AI:** the `idotmatrix` component, its protocol implementation, the font table
and this README were written by **Hermes Agent (Nous Research)** in a human-directed session.
DonKracho's code was not modified, only used as a structural starting point. The protocol
knowledge comes from the public reverse-engineering work credited below — no vendor app was
decompiled for this project.

## Protocol sources

The message formats implemented here follow the public protocol documentation:

- [8none1/idotmatrix](https://github.com/8none1/idotmatrix) — first packet notes (screen on/off,
  text header, CRC32, text modes, colour modes)
- [markusressel/idotmatrix-api-client](https://github.com/markusressel/idotmatrix-api-client) —
  Python reference implementation (`modules/text.py`, `modules/common.py`, `protocol.py`)
- [Wolphwood/js-idotmatrix-library](https://github.com/Wolphwood/js-idotmatrix-library) —
  JS reference and BLE architecture (service 0x00FA, write 0xFA02, notify 0xFA03)

Fonts: `components/idotmatrix/fonts.h` holds four 8x16 bitmap fonts (ASCII 0x20–0x7E), all generated
by `tools/gen_fonts.py`:

- **Standard** — from [dhepper/font8x8](https://github.com/dhepper/font8x8) `font8x8_basic.h` (public
  domain), each row doubled
- **Fett** — synthetic bold from the same public-domain table (every pixel row shifted one pixel wider)
- **Arcade** — Press Start 2P (SIL Open Font License 1.1, `licenses/OFL-PressStart2P.txt`), 8x8 grid,
  rows doubled
- **Schmal** — Silkscreen (SIL Open Font License 1.1, `licenses/OFL-Silkscreen.txt`), 8x8 grid, rows
  doubled
- **Tiny5** — Tiny5 (SIL Open Font License 1.1, `licenses/OFL-Tiny5.txt`), 8px raster, rows doubled

## Features

| Entity | Key | What it does |
| --- | --- | --- |
| `text` | (`platform: idotmatrix`) | Text to show; writing it uploads the text to the panel |
| `text` | `kind: panel_address` | BLE address of the panel (`AA:BB:CC:DD:EE:FF`); set at runtime, stored in flash, connection re-established immediately |
| `number` | `brightness` | Display brightness, 5–100 |
| `number` | `text_speed` | Scroll speed, 0–100 |
| `select` | `text_mode` | Named text motion/effect: Feststehend (fixed), Laufschrift (marquee), Rückwärts (reversed marquee), Senkrecht hoch (vertical rising), Senkrecht runter (vertical lowering), Blinken (blinking), Verblassen (fading), Tetris, Füllen (filling) — option index = protocol value 0–8 |
| `select` | `text_color_mode` | Named colour mode: Weiß (white), Eigene Farbe (fixed RGB colour from the light entity), Regenbogen / Regenbogen 2–4 (gradient modes) — option index = protocol value 0–5 |
| `select` | `font` | Bitmap font: Standard, Fett, Arcade, Schmal, Tiny5 (see Fonts below); the text is re-sent immediately |
| `select` | `text_size` | Character cell: Klein (8x16) or Groß (16x32, glyphs scaled 2x, ~3x BLE traffic per character); re-sends the text |
| `select` | `render_mode` | Anzeigemodus: Klassisch (Panel-Text, 4 characters per line) or Pixel-Text (ESP32-rendered 3x5 font, 6×5 = 30 characters, differential pixel updates — see Pixel-Text mode below) |
| `switch` | `screen` | Screen on / off |
| `light` | (`platform: idotmatrix`) | RGB text colour and display brightness (as a light: on/off, colour, brightness) |

Component options (`idotmatrix:`):

- `text_cell: 16` (default) — initial character cell: compact 8x16 pixels, or `32` — 16x32 cell
  (glyphs scaled 2x); can be changed at runtime with the `text_size` select
- `text_speed`, `text_mode`, `text_color_mode` — initial values for the entities above
  (`text_mode` / `text_color_mode` accept the protocol numbers 0–8 / 0–5)

Beyond the entities, lambdas can call the component directly, e.g.
`id(idm).set_text("HALLO");`, `id(idm).set_screen(false);`,
`id(idm).set_brightness(40);`, `id(idm).set_color(255, 0, 0);`,
`id(idm).set_panel_mac("AA:BB:CC:DD:EE:FF");`.

### Panel address at runtime

`ble_client` normally needs the panel's MAC at build time. This component can take it at runtime
instead: add a second text entity with `kind: panel_address` (see `idotmatrix-panel.yaml`). The
component validates the input, stores it in the ESP32's preferences (`idotmatrix_panel_mac`), hands
it to its `ble_client` (`set_address()`), and reconnects — so **one firmware binary works for every
panel**. A `mac_address` given in the `ble_client:` block of the YAML still wins and is migrated into
the preferences; leave it at `00:00:00:00:00:00` to configure the address from the web UI.

### How the text message looks on the wire

16-byte header (total length, payload length, CRC32 of the payload, `0x0C` footer) followed by
14 bytes of metadata (character count, text mode, speed, colour mode, RGB, background mode and
colour) and, per character, the separator `02 FF FF FF` (8x16 cell) or `05 FF FF FF` (16x32
cell) plus the row-major bitmap (bit 0 = leftmost pixel). Chunks are written 20 ms apart like
the vendor app; the chunk size follows the negotiated MTU, and writes use
write-without-response when the characteristic offers it (otherwise write-with-response).

### Pixel-Text mode (more text on the 32x32 panel)

The panel's own text renderer advances 8 pixels per character, so a 32x32 screen shows only four
characters per line. The optional **Pixel-Text** render mode (`Anzeigemodus` select, YAML:
`render_mode: 1`; `-1` keeps the last web-UI choice in flash) turns this around: the ESP32 keeps its
own 32x32 framebuffer and draws the text with an embedded 3x5 pixel font (`pixel3x5.h`, own work,
ASCII 0x20–0x7E, lowercase mapped to uppercase). Words wrap at six characters per line, five lines
(30 characters) fit on screen, short texts are centred. The Textmodus (`text_mode`) is honoured in
this mode too: `0` fixed, `1` marquee right→left, `2` marquee left→right, `3`/`4` vertical up/down,
`5` blinking, `6` fading (pulsing). The ESP32 computes the frames and only sends the pixels that
changed between two frames; `7`/`8` (Tetris, filling) stay classic-mode only and fall back to fixed.
The tempo (`text_speed` 0–100) sets the frame interval.

Three pixel-only effects follow the ideas of the MIT-licensed ASCII animation collection
[ascii-magic-art](https://github.com/kailashsr38/ascii-magic-art) (bouncing letters, decode reveal) —
no code taken: its pieces are 40–120 character grids drawn by JavaScript in a browser and do not fit
a 32x32 LED matrix. Here they work on the 3x5 text: mode `9` bounce (letters drop in one by one,
bounce briefly and settle, then the line slides off), `10` decode (cipher characters flicker, then
the text resolves left to right), `11` wave (letters bob up and down). In the app these are the
options 9–11 of `Textmodus` and are enabled only in Pixel-Text mode (`POST /api/text` accepts
`mode=0…11`; values above 8 are clamped to 0 in classic mode).

Updates are differential: `frame_` holds what the panel is showing, `target_` the newly rendered
text, and only pixels whose colour actually changed are transmitted:

- enter drawing mode `05 00 04 01 01`, leave `05 00 04 01 00` (command `04 01`; both are documented
  and verified in [idotmatrix-api-client's DEVICE-PROTOCOL.md](https://github.com/markusressel/idotmatrix-api-client/blob/main/docs/DEVICE-PROTOCOL.md))
- pixel command `<len> 05 01 00 <r> <g> <b> <x> <y> …` — one command carries up to 255 coordinates
  of a single colour; the component packs as many coordinates per command as fit into one BLE write
  (253 pixels at MTU 517), so a single write is ≤ 513 bytes and no long write is needed
- on entering pixel mode the screen is cleared once (1024 black pixels, five commands); after that
  a text change costs roughly the changed pixels only — e.g. a short event line is one command of a
  few hundred bytes — and if the new text equals the old one, nothing is sent
- text and colour changes are queued behind in-flight writes instead of discarding the queue, and
  after a reconnect the mode is re-entered, the screen cleared and the current text redrawn

Limits/notes: text colour is the current light colour (`Farbe`), the panel's `Farbmodus`,
`Schriftart` and `Schriftgröße` settings do not apply in this mode; the font
is upper-case-only. A fixed text shows the first five lines (30 characters); Textmodus and Tempo
animate or scroll it (see above).

### Panel app: tabs Text and Malen (device root `/`, also `/mal` and `/app`)

Open `http://idotmatrix-panel-xxxx.local/` — the device's root URL serves this app now (the
component's HTTP handler is registered before ESPHome's own web server and claims `/`). Two large
tabs sit at the top: **Text** and **Malen**.

- **Text** — text box, colour palette, `Anzeigemodus` (classic panel text or Pixel-Text 3×5),
  **`Schrifteffekt` as twelve visible buttons** (Feststehend, Laufschrift → links/rechts, Senkrecht
  hoch/runter, Blinken, Pulsieren, Tetris, Füllen, Federn, Entschlüsseln, Welle — not a dropdown any
  more), tempo, brightness. Buttons that do not exist in the selected render mode are greyed out and
  the hint line says which ones; the colour is forced to "Eigene Farbe" when sent from the app so
  it works in both modes. It posts `POST /api/text?t=…&render=…&mode=…&speed=…&r=…&g=…&b=…` and
  `POST /api/bright?b=…`; `GET /api/state` returns `key=value` lines (kind, size, connection, mode,
  speed, brightness, colour, frame count, fps, playing, `fx`, `show=text|anim`).
- **Malen** — a 32x32 canvas with pen, eraser, bucket fill, undo, clear, eight colours plus a
  custom colour and two stamp buttons (heart, smiley). Every stroke is sent as soon as you lift the
  finger/mouse; the image is redrawn on the panel in the selected colour, again differentially
  through the same `05 01` pixel commands as Pixel-Text mode. A new `Text` value, a different
  `Anzeigemodus` or picking `Klassisch` ends the drawing mode; picking a colour later repaints the
  drawing in that colour. Controls that need at least two frames (Abspielen, tempo, Geisterbilder)
  are disabled while only one frame exists.

Under the Text tab a folded block **Gerät & klassischer Text** keeps what the ESPHome web page used
to provide (the page at `/` is the app now; ESPHome's own dashboard is no longer reachable in the
browser, its entities still answer on their REST/API endpoints): `Bildschirm` on/off
(`POST /api/screen?on=0|1`), `Schriftart` and `Schriftgröße` for classic text
(`POST /api/style?font=0…4&size=0|1`), `Farbmodus` (`cmode=0…5`, sent along with `/api/text`), and
the panel's BLE address (`POST /api/panel?mac=AA:BB:CC:DD:EE:FF`, validated before it is applied).
`GET /api/state` additionally reports `font`, `size`, `cmode`, `screen`, `mac`.

The page is also a small animation editor for up to 16 frames of 32x32 (1-20 frames per second):

- frame strip with thumbnails; **+ Neues Bild** inserts a blank frame, **Bild kopieren** duplicates
  the current one, **Bild löschen** removes it; the current frame is what you draw on
- **Geisterbilder** (onion skin, on by default) shows the previous and the next frame merged and
  faded to 25 % under the current frame — the same idea as Piskel's `OnionSkinRenderer`, which
  merges both neighbours into one overlay drawn at lower opacity
- **Abspielen/Pause** previews the animation in the browser and tells the panel to run it; the
  ESP32 stores the frames and does the playback itself, sending only the pixels that changed between
  two frames, so the display keeps animating without the browser being open
- frames, fps, colour and the onion-skin switch are kept in the browser's `localStorage` and pushed
  to the panel again when the page is opened

Wire format of the upload (no extra entity, no MQTT): `POST /mal/frame?i=<0-15>&v=<base64>` stores
one frame; `POST /mal/anim?n=<count>&fps=<1-20>&play=<0|1>&i=<current>&r=<0-255>&g=…&b=…` sets the
animation and what the panel shows now (`r`/`g`/`b` optional, they set the light colour like `Farbe`).
`v` is 128 bytes = 1024 bits, one bit per pixel (`byte = p >> 3`, `bit = 1 << (p & 7)`, `p = y*32+x`),
base64url-encoded without padding (171 characters). `POST /mal/set?v=…&r=…&g=…&b=…` still shows a
single image (and stops playback). `GET /mal/status` returns `<connected> <playing> <frame> <fps>
<count>` (first value `1` when the panel's BLE link is up). Frames survive a text-less reconnect:
after reconnecting the component re-enters drawing mode and sends the current frame again.

The HTTP handler is registered via `web_server_base::add_handler()` in the component's `setup()`.
Do not call `web_server_base::init()` there — that starts the HTTP server before lwIP is up and
crashes the device in a boot loop; the `web_server` component calls `init()` itself after Wi-Fi.

### Pixelmaler single-device game (`/pixelmaler`)

The panel app links to a separate **Pixelmaler** page for the real-hardware test. Version 1.13.0 keeps
the game state in one browser and does not synchronise multiple phones:

- 1 to 8 players, with no demo players preconfigured. Players can all be removed; at least one is required
  to start. Player and team names can be changed by double-clicking or double-tapping them in the setup.
  Enter or leaving the field saves the new name, Escape cancels. Empty and duplicate names are rejected.
  The two play modes are **Jeder gegen jeden** and **Teams**. Team mode requires at least two represented
  teams and a valid team assignment for every player.
- Every round contains one turn for each player in sequence. Each turn has its own adjustable drawing time,
  a five-second countdown and multiple terms. The next drawer starts automatically; only a new round needs
  a separate button press. The planned duration includes all players, rounds and countdowns, but excludes
  waiting for the host's scoring decision.
- After **Richtig**, the host selects the person who guessed. In free mode every other player is eligible.
  In team mode only another member of the drawer's team is eligible, and the point goes to that team.
  **Ohne Punkt weiter** and **Überspringen** award no point. If the drawing time expires, the scoring dialog
  opens instead of discarding the current term. The host can still award the point or explicitly choose
  **Kein Punkt, Zug beenden**. This also applies when **Richtig** is pressed at the deadline. A scoreboard is
  visible during play, and the final page contains winners, full standings, round summaries and the term history.
- A 32×32 canvas with pen, eraser, bucket fill and clear. Eight palette colours are stored per pixel.
  Changing the selected colour affects only new strokes and fills; existing pixels keep their colour.
  Claims, voting and synchronisation between multiple phones are not included.
- Drawing sends eight requests to `POST /pixelmaler/set?i=<0-7>&v=<base64>`; the last request adds
  `&last=1`. Each `v` contains 128 bytes of palette indices (0 = empty, 1-8 = the eight RGB colours),
  base64url-encoded without padding. The firmware applies the image only after all 1024 pixels have
  arrived and groups changed pixels by RGB colour for the panel's existing pixel commands. Actual colour
  output still depends on the panel and must be verified on the hardware.
- The fixed list contains the 60 approved terms. One shuffled stack is shared across drawer turns and
  rounds and is drawn without replacement. After all 60 terms have been used, a new stack is shuffled.
  Direct repeats are prevented within the stack and at stack, turn and round boundaries.
- The mobile layout uses 16 px form text, at least 44 px touch targets, a compact two-column setup,
  dynamic viewport height and safe-area padding. At Peter's explicit request, the viewport and additional
  CSS/JavaScript handlers try to block pinch zoom. Browser support varies: iOS Safari can still allow zoom,
  so this must be checked on the actual phone. The restriction can reduce accessibility.
- The page polls `GET /mal/status` for the real BLE connection state. Opening the page does not upload an
  old or blank image. Starting or leaving a turn or round clears the panel. An HTTP success means that the Atom S3
  accepted the image data, not that the physical panel has already displayed it; the test person must
  verify the panel itself. The older `/mal/set` route remains available for the original monochrome app.

### Scratch (TurboWarp Desktop): blocks for the panel

Plain Scratch cannot talk to Bluetooth or arbitrary HTTP endpoints, so the panel ships a small
custom extension for [TurboWarp Desktop](https://turbowarp.org/desktop) — the Scratch mod with the
same block language:

- `GET /scratch` — short German instructions for kids/parents (linked as "Scratch" in the app header).
- `GET /scratch/extension.js` — the extension (unsandboxed, plain JS, no dependencies).

Blocks of the `iDotMatrix-Panel` category: `zeige Text [ ] in [Farbe]` (classic scrolling text;
`Regenbogen` uses the rainbow colour mode), `setze Pixel x [ ] y [ ] auf [an/aus]` (local 32×32
grid, x 0–31 left→right, y 0–31 top→bottom), `leere das Bild`, `zeige Bild in [Farbe]`
(base64url bits to `/mal/set`, same layout as the app), `Helligkeit [ ] %` (`/api/bright`),
`Bildschirm [an/aus]` (`/api/screen`), `Panel-Adresse ist [ ]` / reporter `Panel-Adresse`
(default `http://idotmatrix-panel.local`), `prüfe, ob das Panel antwortet` and boolean
`Panel antwortet?` (`/api/state` contains `kind=idotmatrix`).

TurboWarp Desktop loads the extension from the panel's URL: Extensions → *Load custom extension
from URL* → `http://idotmatrix-panel.local/scratch/extension.js`. Cross-origin use needs CORS:
`web_server_base` already adds `Access-Control-Allow-Origin: *` to all responses; the component
answers `OPTIONS` on its routes with `204` plus `Access-Control-Allow-Methods`,
`Access-Control-Allow-Headers` and `Access-Control-Allow-Private-Network: true`. (A browser page
served over HTTPS still cannot call `http://…local` — mixed content — which is why TurboWarp
Desktop, not the web editor, is required.)

### REST: sending messages (also Minecraft notifications) — `POST /api/order`

The panel's own HTTP server is the interface for external services — no MQTT, no Home Assistant.
The intended input is the order line of the player service (`GET /v1/players/<key>/display` →
`<farbe>|<nr>|<text>`):

```
curl -X POST "http://idotmatrix-panel-xxxx.local/api/order?line=w%7C42%7C2%2F5%20ALEX%20BOB"
# -> 200 "ok",  "unveraendert" if the number equals the last one, 400 with a short reason otherwise
```

- `<farbe>`: `g` green (player joined), `r` red (left), `d` orange (died), `b` rainbow (colour
  cycle), `w` white (steady state / anything else) — same mapping as the iPixel player board.
- `<nr>`: sequence number; the panel only reacts when the number differs from the last accepted one,
  so polling the same order repeatedly causes no traffic. It is kept in RAM only (after a reboot the
  next poll is shown once).
- `<text>`: at most 500 bytes, displayed as classic marquee text; this leaves a running drawing/
  animation and ends Pixel-Text mode.
- `line` must be URL-encoded (spaces `%20`, `|` `%7C`). Further routes: `GET /api/state`,
  `POST /api/text?t=…&render=0|1&mode=0…11&speed=0…100&r=…&g=…&b=…`, `POST /api/bright?b=5…100`.
- No authentication (LAN/device network only); anyone who can reach the device can post.

Who calls it? Either a small cron/script next to `mc-players-api` that polls
`/v1/players/<key>/display` (with `X-Api-Key`) and posts the line to the panel, or — like the iPixel
firmware — an `http_request` poller inside the device YAML. The latter is not implemented in the
iDotMatrix component yet.

## Installation

### Option A: Web installer in the browser (no toolchain)

Open **<https://tilllt.github.io/ESPHome-component-idotmatrix/>** in Chrome or Edge and follow the
steps on the page: flash the finder firmware over USB, read the panel's BLE address from the serial
log console shown in the dialog, flash the operating firmware, enter Wi-Fi in the Improv prompt and
type the address into the device's **Panel-Adresse** field. No compilation happens on the user's
machine.

- `idotmatrix-finder.yaml` is the finder firmware: ESP32-S3 / M5Stack AtomS3, logs on the native USB
  port (`USB_SERIAL_JTAG`), Wi-Fi provisioned over USB via `improv_serial`, BLE scan listing every
  unique address once. It only prints **panel candidates** — devices whose name starts with `IDM-`
  (or `iPixel-`), that advertise manufacturer company ID `0x5254` ("RT", the firmware used by
  iDotMatrix panels, present even when a panel advertises without a name), or that advertise service
  `0x00FA`. All other devices are counted silently; a 30 s status line reports total devices and
  repeats the candidate addresses/names (so they don't get lost when the browser console attaches
  after boot). Output format:
  `KANDIDAT AA:BB:CC:DD:EE:FF  IDM-1a2b3c  (-52 dBm)  [Name,0x5254]  Herstellerdaten: 70 03 04 0C 00 01 04`.
- `idotmatrix-panel.yaml` is the operating firmware: same board, Improv Wi-Fi, no `secrets.yaml`,
  all entities (text, panel address, number, switch, light) in the device web UI. Its
  `ble_client:` address is a zero placeholder; the real address comes from the `Panel-Adresse` text
  entity at runtime.
- Both binaries are built by GitHub Actions ([`.github/workflows/pages.yml`](.github/workflows/pages.yml))
  on every push to `main` and deployed to GitHub Pages together with `docs/` — the repository does
  not contain compiled binaries, only manifests (`docs/finder/`, `docs/panel/`).

### Option B: ESPHome Device Builder (desktop app)

1. Copy `idotmatrix-ESP32-S3.yaml` into the ESPHome configuration directory
   (`C:\Users\<name>\esphome\` on Windows, you can rename it).
2. Create `secrets.yaml` next to it:

   ```yaml
   wifi_ssid: "MeinNetz"
   wifi_password: "geheim"
   hotspot_password: "mindestens8zeichen"   # free choice, fallback AP password
   idotmatrix_mac: "AA:BB:CC:DD:EE:FF"      # BLE address of the panel, see below
   esphome_api_key: "…"                     # 32 bytes base64: openssl rand -base64 32
   esphome_ota_password: "…"                # free choice
   ```

3. Open the device in the dashboard and install it via USB. Requirements: ESPHome 2026.12.0+
   (the desktop app fetches current releases itself), Git for Windows installed (the external
   component is loaded from GitHub).
4. After flashing, the device serves a small web UI at `http://<device-name>.local` (and in
   ESPHome Device Builder) where you can type text, change speed/mode/colour and switch the
   screen off.

### Option C: ESPHome CLI

```bash
pip install esphome          # >= 2026.12.0
esphome run idotmatrix-ESP32-S3.yaml
```

### Finding the BLE address of the panel

The iDotMatrix app does not show the panel's MAC address. Scan for it: the panel advertises
with a name starting with `IDM-`, e.g. `AA:BB:CC:DD:EE:FF IDM-xxxx`. Any BLE scanner app
(nRF Connect on Android), a Windows BLE tool, or a minimal ESPHome config with
`esp32_ble_tracker` and an `on_ble_advertise` lambda will do; make sure the vendor app is
closed while scanning and the panel is awake, since only one BLE central can talk to the panel
at a time.

### Example config

[`idotmatrix-ESP32-S3.yaml`](idotmatrix-ESP32-S3.yaml) builds for an M5Stack AtomS3 (ESP32-S3,
8 MB flash, no PSRAM; ESPHome 2026.12.1: RAM 39 %, flash 31 %). It includes Wi-Fi with fallback
access point, web server, OTA, API encryption and all entities above; Wi-Fi, OTA and device
name can be adapted as usual.

## Status and limitations

Compiled and validated with ESPHome 2026.12.1 (esp-idf), but **not yet verified on physical
hardware** by the author — the first test on a real panel is still open. If the panel stays
black, check the log lines

```
idotmatrix: verbunden: handle=…, ohne Antwort=…, MTU=…
idotmatrix: Text anzeigen (5 Zeichen): 'HALLO'
```

Not implemented: image/GIF upload, clocks, effects, countdown, scoreboard, alarm, password
setup, screen flip. The panel must not be connected to the iDotMatrix app while ESPHome talks
to it. Known good companion hardware: ESP32-S3 with 8 MB flash or more (the component needs no
PSRAM). The ESP-IDF framework is required; the Arduino framework is not supported.

## Contributing

Issues and pull requests are welcome — especially hardware test reports from other panel sizes
(16x16, 64x64) and firmware versions. Upstream improvements may also be proposed to
[DonKracho](https://github.com/DonKracho/ESPHome-component-iPixel-ble) as a pull request.

## Credits

- [DonKracho](https://github.com/DonKracho) — original ESPHome iPixel BLE component this fork
  is derived from (structure, BLE connection code, entity patterns)
- [8none1](https://github.com/8none1/idotmatrix),
  [markusressel](https://github.com/markusressel/idotmatrix-api-client),
  [Wolphwood](https://github.com/Wolphwood/js-idotmatrix-library) — protocol reverse
  engineering and documentation
- [Erriez](https://github.com/Erriez/ErriezCRC32) — CRC32 library (MIT)
- [dhepper](https://github.com/dhepper/font8x8) — 8x8 ASCII font (public domain)
- ESPHome and its `ble_client` component
- AI assistance: Hermes Agent (Nous Research) — component and README
