if your shell's pio is a different/older version than the extension's, output or behavior can differ confusingly — safest bet is the integrated VS Code terminal (Ctrl+` ), which the extension configures with its own pio on PATH automatically.


# Build only (no flash) — good for "did my fix compile" checks
pio run -e diymore_s3_screen

# Build + flash
pio run -e diymore_s3_screen -t upload

# If you have multiple boards plugged in and need to pin the port:
pio run -e diymore_s3_screen -t upload --upload-port /dev/ttyUSB0

# Build + flash + immediately open the serial monitor
pio run -e diymore_s3_screen -t upload -t monitor
If you ever want to confirm which pio you're actually running: which pio vs ls ~/.platformio/penv/bin/pio — if they differ, prefix commands with the full path to the extension's copy to be certain.

Updating/testing the PWA
Given the PWA is on Vercel (memory: VITE_RELAY_URL=wss://weather-potato-production.up.railway.app) and your current branch is feature/bedside-tft-screen, not main:


cd PWApp

# Local dev server — fastest way to see your i18n/mirror-card changes live
npm run dev

# Production-style build, just to catch build-time errors before deploying
npm run build
Deploying is a separate, more consequential step — pushing this branch would likely create a Vercel preview deployment rather than touch production (assuming Vercel's default per-branch preview behavior is enabled on this project), but I'd rather confirm that's what you want before either of us pushes anything. Want to test locally via npm run dev first, and handle the merge-to-main/deploy question once the firmware side is actually working end to end?

OTA admin page built at /ota-admin (unlisted, own password gate — change ADMIN_PASSWORD in OtaAdmin.tsx before relying on it). Per your choices: firmware hosted via GitHub Releases, simple localStorage password. You pick a potato, paste the release's firmware URL + the device's OTA token, hit send — it opens its own WebSocket to the relay and shows live progress via the ota_progress broadcasts the firmware already sends.

One real gap worth knowing about: the OTA token is still only visible via the device's serial monitor at boot — there's no remote way to retrieve it yet. For your office-to-parents'-house use case, you'll want to note the token down before you leave, or we build a way to fetch it remotely later (that itself needs an auth story, so I didn't fold it into this pass).