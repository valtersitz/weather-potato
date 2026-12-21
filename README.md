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
- Night mode: DIM 08:00–21:00, OFF 21:00–08:00, checked once a minute. A touch wakes/brightens for ~60s regardless of the window (works now on diymore; blocked on the breadboard pending its touch pinout — see TODO).
- DST-aware time (`configTzTime` with a real Europe/Paris POSIX TZ string) — fixes a latent bug where the old fixed `UTC+2` offset was wrong every winter. Applies to **every** build, not just screen ones.
- Offline handling: screen redraws every 30s independent of fetch success, so WiFi drops show a last-known-data + offline banner instead of freezing (previously dead code — `wifiConnected` was hardcoded `true`).
- Language: NVS-persisted `screenLanguage`, `/language` GET/POST relay endpoint, PWA's language toggle pushes to the device. **French screen text is unaccented ASCII** (é→e, à→a) — no accented font loaded yet, see TODO.

**PWA:**
- Bilingual dashboard (`dashboard.*` keys in `translations.ts`), language toggle in the burger menu.
- `BoardMirrorCard`: auto-detects a screen-equipped potato from the presence of `extended` fields in `/weather` (not a separate manual toggle) and shows the richer layout.
- `has_screen` threaded through `PotatoConfig`, captured during onboarding.

**OTA (picked back up after ~10 months idle):**
- Two independent paths exist:
  1. **Remote, relay-triggered** (`ota_request` WS message → `performOTA()` downloads + flashes from a URL). Token check was **commented out** with a `TODO: uncomment before production` note — re-enabled this session since nothing currently depends on the disabled state (no PWA UI sends a token yet).
  2. **Local manual upload** (`/ota` + `/otaUpdate` HTTP form, same-WiFi-network only). **No authentication at all** — anyone on the household WiFi can upload arbitrary firmware. Flagged, not yet fixed — needs a decision on the auth mechanism (URL token param? Basic auth?) before this is safe to rely on.
- PWA trigger UI now exists: `/ota-admin` (unlisted route, not linked from any menu, own localStorage password gate — see `OtaAdmin.tsx`). Firmware hosting is GitHub Releases (attach the `.bin` to a release, paste the asset URL into the page). The OTA token still has to be read off the device's serial monitor and pasted in manually — no remote way to retrieve it yet.

## Known gaps / upcoming TODO

- **ILI9488 breadboard touch pinout unknown** — the module is touch-capable per its listing, but we don't have its controller's pin/polarity. Blocks touch-wake on that build specifically (diymore already works). Need a datasheet/photo like the one that unblocked the diymore board.
- **Accented French font** — current FR text is ASCII-only. Both LovyanGFX and Arduino_GFX bundle u8g2 font examples with real Latin-1 glyph data (confirmed via their installed library sources, not assumed), but exact per-font glyph coverage needs verification and another hardware round-trip. Deferred as a discrete follow-up, not started.
- **Local OTA endpoint has no auth** (see above).
- **PWA not deployed to production** — all of this session's work (bilingual dashboard, mirror card, language sync) only exists on `feature/bedside-tft-screen` and/or local dev. The installed/bookmarked production PWA is still pre-session code. This is also why the device-language toggle "doesn't work" from the PWA — the code that calls it was never deployed, not a bug.
- **Diymore board touch + PWM dimming now work** (I2C touch via AXS15231B's actual protocol, Arduino `ledcSetup`/`ledcAttachPin` for real backlight PWM — both initial approaches were wrong, fixed from community research on this exact board).
- **OTA admin page's password is a hardcoded placeholder** (`ADMIN_PASSWORD` in `OtaAdmin.tsx`) — change it before relying on this for anything. It's a convenience gate, not real auth; the device's `otaToken` check is still the actual security boundary.
- Family photo on screen — requested, explicitly deferred as a "for future" idea.
- `PROPOSED_MAIN_CPP.md` in the repo root is a stale early draft (pre-dates almost everything above) — safe to delete, kept for now since removing it wasn't explicitly requested.

## Other docs in this repo

- `relay-server/README.md`, `DEPLOYMENT.md`, `VERCEL_DEPLOYMENT.md`, `QUICKSTART.md` — relay server setup/deploy.
- `PWApp/README.md`, `GETTING_STARTED.md`, `PWA_README.md`, `ESP32_BLE_REQUIREMENTS.md`, `VERCEL_DEPLOYMENT_GUIDE.md` — PWA setup/deploy.
- `HTTPS_SETUP.md`, `DEBUGGING_IOS_AP.md`, `IOS_DEBUGGING_SIMPLE.md`, `TESTING_CHECKLIST.md` — earlier debugging notes, not updated this session (not touched by the bedside screen work).
