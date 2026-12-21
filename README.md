# Weather Potato

An ESP32-based IoT weather station with a companion PWA, in three physical personalities sharing one firmware codebase:

1. **Silicone potato** — NeoPixel ring + buzzer + capacitive touch, no screen. (`env:upesy_wroom`)
2. **Bedside breadboard** — classic ESP32-WROOM + 3.5" ILI9488 SPI TFT, no LED/buzzer. (`env:upesy_wroom_screen`)
3. **Bedside diymore** — ESP32-S3 all-in-one board (silkscreen "SC3248W535", JC3248W535/AXS15231B clone) with its QSPI touchscreen built in, no LED/buzzer. (`env:diymore_s3_screen`)

Status date: 2026-12-21.

## Architecture

- **Firmware**: PlatformIO, Arduino framework, `src/main.cpp` (monolithic) + `src/display/` (screen driver, only compiled for screen builds).
- **PWA**: Vite + React + TypeScript, `PWApp/`. Hosted on Vercel.
- **Relay**: Node.js WebSocket server, `relay-server/`. Hosted on Railway. (Vercel can't do WebSocket, hence the separate relay.)
- Weather data: Open-Meteo (free, no key) — **not** Meteomatics; the project migrated off that early on.

## Build matrix

All three environments live in one `platformio.ini`, selected by capability flags so the default potato build (`env:upesy_wroom`) is never touched by anything screen-related:

| Flag | Meaning |
|---|---|
| `HAS_SCREEN` | Compiles `src/display/`, expands the Open-Meteo fetch (feels-like, humidity, rain chance, 15-min precip, day forecast), adds `has_screen`/`extended` fields to the PWA-facing JSON |
| `SCREEN_DRIVER_AXS15231B` | Selects the diymore board's QSPI/Arduino_GFX driver instead of the breadboard's SPI/LovyanGFX one |
| `NO_LED_BUZZER` | Disables NeoPixel + buzzer init and makes their control functions no-ops — critical on the diymore board, where GPIO21 (the buzzer pin on classic ESP32) is that board's QSPI data line |
| `NO_CAP_TOUCH` | Disables the touch/capacitive-pad block entirely. Only set for the ILI9488 breadboard build — its touch controller's pinout isn't documented yet |

Touch is a wake/brighten signal on screen builds (`Display::notifyTouch()`), not a weather-fetch trigger like the potato's capacitive pad — same debounce code, different action, branched via `#if HAS_SCREEN` inside the shared touch handler in `main.cpp`.

## Current status (what's implemented)

**Firmware, all screen builds:**
- Expanded weather model: current temp/condition, feels-like, humidity, rain chance (1h, from hourly probability), 15-min precip *amount* (not probability — Open-Meteo's free tier doesn't have 15-min probability data), day min/max, a derived `rainSoon` flag.
- Screen layout: big temperature (unchanged size per explicit feedback), weather icon, one metric per line (was combined pairs — overflowed the screen width, fixed), small footer.
- Icons: sun/cloud/rain/snow/fog/thunderstorm + a potato mascot — generated programmatically (Python/PIL rasterization, not hand-drawn), 32x32 1bpp, same bitmap format works unchanged on both LovyanGFX and Arduino_GFX.
- Degree symbol (°): uses byte `0xF8` in the existing default font, confirmed present in both libraries' bundled font data — no new font needed for this specific glyph.
- Pre-onboarding screen: shows device ID + setup URL while waiting for BLE pairing, instead of a blank/black screen.
- Night mode: DIM 08:00–21:00, OFF 21:00–08:00. A touch wakes/brightens for ~60s regardless of the window (works now on diymore; blocked on the breadboard pending its touch pinout — see TODO). Checked every 5s (not the originally-planned 60s) — at 60s granularity, reverting from BRIGHT back to DIM after a touch could take up to ~120s because the check runs on its own fixed schedule, unaligned with when the touch happened; reads as "doesn't work" to anyone watching for exactly 60s.
- Diymore board touch + backlight PWM: both initially **wrong approaches**, since fixed from community research on this exact board (AXS15231B is in-cell/TDDI — touch is I2C protocol, not a GPIO interrupt pin; backlight needed Arduino's `ledcSetup`/`ledcAttachPin` API specifically, not the ESP-IDF-native `driver/ledc.h` calls the buzzer uses elsewhere). Both confirmed working on real hardware.
- Pre-onboarding screen no longer gets silently overwritten: the periodic screen-redraw loop used to run unconditionally, so ~30s after `drawSetupScreen()` ran, it got replaced by a weather screen built from data that was never fetched (0°C, blank condition) — even while still waiting for first-ever BLE pairing. Now gated on whether WiFi credentials have ever been saved (`wifiSSID.length() > 0`), so "never onboarded" and "onboarded but currently offline" are handled differently, as they should be.
- DST-aware time (`configTzTime` with a real Europe/Paris POSIX TZ string) — fixes a latent bug where the old fixed `UTC+2` offset was wrong every winter. Applies to **every** build, not just screen ones.
- Offline handling: screen redraws every 30s independent of fetch success, so WiFi drops show a last-known-data + offline banner instead of freezing (previously dead code — `wifiConnected` was hardcoded `true`).
- Language: NVS-persisted `screenLanguage`, `/language` GET/POST relay endpoint, PWA's language toggle pushes to the device. **French screen text is unaccented ASCII** (é→e, à→a) — no accented font loaded yet, see TODO.

**PWA:**
- Bilingual dashboard (`dashboard.*` keys in `translations.ts`), language toggle in the burger menu (also pushes the choice to the device via `/language`, so PWA and screen stay in sync).
- `BoardMirrorCard`: auto-detects a screen-equipped potato from the presence of `extended` fields in `/weather` (not a separate manual toggle) and shows the richer layout.
- `has_screen` threaded through `PotatoConfig`, captured during onboarding.
- Tapping the potato image itself now refreshes the weather (`WeatherPotato`'s `onRefresh` prop), not just the bottom button — which stays as a fallback.
- `/ota-admin`: unlisted route for pushing firmware remotely — see OTA section below.

**OTA (picked back up after ~10 months idle):**
- Two independent paths exist:
  1. **Remote, relay-triggered** (`ota_request` WS message → `performOTA()` downloads + flashes from a URL). Token check was **commented out** with a `TODO: uncomment before production` note — re-enabled this session since nothing currently depends on the disabled state (no PWA UI sends a token yet).
  2. **Local manual upload** (`/ota` + `/otaUpdate` HTTP form, same-WiFi-network only). **No authentication at all** — anyone on the household WiFi can upload arbitrary firmware. Flagged, not yet fixed — needs a decision on the auth mechanism (URL token param? Basic auth?) before this is safe to rely on.
- PWA trigger UI now exists: `/ota-admin` (unlisted route, not linked from any menu, own localStorage password gate — see `OtaAdmin.tsx`). Firmware hosting is GitHub Releases (attach the `.bin` to a release, paste the asset URL into the page). The OTA token still has to be read off the device's serial monitor and pasted in manually — no remote way to retrieve it yet.

## Known gaps / upcoming TODO

- **ILI9488 breadboard touch pinout unknown** — the module is touch-capable per its listing, but we don't have its controller's pin/polarity. Blocks touch-wake on that build specifically (diymore already works). Need a datasheet/photo like the one that unblocked the diymore board.
- **Accented French font** — current FR text is ASCII-only. Both LovyanGFX and Arduino_GFX bundle u8g2 font examples with real Latin-1 glyph data (confirmed via their installed library sources, not assumed), but exact per-font glyph coverage needs verification and another hardware round-trip. Deferred as a discrete follow-up, not started.
- **Local OTA endpoint (`/ota` + `/otaUpdate`) has no auth at all** — anyone on the household WiFi can upload arbitrary firmware. The relay-triggered remote path has a real token check; this one doesn't. Needs a decision on the auth mechanism before it's safe to rely on.
- **OTA token has no remote retrieval path** — only visible via the device's serial monitor at boot. Fine standing next to the device, not fine triggering an update from another location. `/ota-admin` currently expects you to paste it in from memory/notes.
- **OTA admin page's password is a hardcoded placeholder** (`ADMIN_PASSWORD` in `OtaAdmin.tsx`) — change it before relying on this for anything. It's a convenience gate against a stumbled-on URL, not real auth; the device's `otaToken` check is still the actual security boundary.
- **PWA deploy currently behind firmware work** — `main` was merged and pushed once already (bilingual dashboard, mirror card, language sync, `has_screen`), but this session's additions (OTA admin page, tap-the-potato-to-refresh) are only local/uncommitted as of this writing — need another commit + push + Vercel redeploy cycle.
- Family photo on screen — requested, explicitly deferred as a "for future" idea.
- `PROPOSED_MAIN_CPP.md` in the repo root is a stale early draft (pre-dates almost everything above) — safe to delete, kept for now since removing it wasn't explicitly requested.

## Deployment gotchas hit so far

- **Railway "Root Directory" must be set to `relay-server`** — the repo root holds firmware + PWA + relay sources together, so Railway's build tool can't auto-detect a single buildable app from the root. One-time fix in the Railway dashboard (Service → Settings → Root Directory), not something expressible in a committed config file for this field.
- **`board_build.usb_cdc_on_boot = 1` alone did not enable Serial on the diymore board** — inspecting an actual verbose build showed the shorthand never translated into the `-DARDUINO_USB_CDC_ON_BOOT=1` compiler define this core version's `Serial` checks at boot. Fixed by setting `-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1` directly as `build_flags`, plus `monitor_rts = 0` / `monitor_dtr = 0` (standard companions for PlatformIO + native-USB ESP32-S3 boards). Verified via an actual verbose build that the flags now reach the compiler and the firmware still builds clean — not yet confirmed that serial output itself appears on real hardware.

## Other docs in this repo

- `relay-server/README.md`, `DEPLOYMENT.md`, `VERCEL_DEPLOYMENT.md`, `QUICKSTART.md` — relay server setup/deploy.
- `PWApp/README.md`, `GETTING_STARTED.md`, `PWA_README.md`, `ESP32_BLE_REQUIREMENTS.md`, `VERCEL_DEPLOYMENT_GUIDE.md` — PWA setup/deploy.
- `HTTPS_SETUP.md`, `DEBUGGING_IOS_AP.md`, `IOS_DEBUGGING_SIMPLE.md`, `TESTING_CHECKLIST.md` — earlier debugging notes, not updated this session (not touched by the bedside screen work).
