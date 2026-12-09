# Amadeus OS (Android)

Native Android rewrite (Kotlin, Jetpack Compose, Material 3, Firebase AI Logic + App Check) of **FG11-Amadeus-OS** (`thanhgiau011627-ui/FG11-Amadeus-OS`).

## Implemented Screens & Features
- **Boot & Steins;Gate Divergence Intro**: Animated boot sequence (`startup.gif`) transitioning into an 11-node World Line Divergence explorer (`1.130205%` to `1.048596%`) with `SOS -> Home` jump.
- **Home OS Shell**: Nixie digital clock header, solar-aware day/night/Daru wallpaper system, 8 reorderable circular module tiles persisted via DataStore, and dual-line system ticker.
- **Amadeus Neural Core & Terminal Chat**: Powered by **Firebase AI Logic** (`gemini-4-hydrogen` with automatic `gemini-3.5-flash-lite` failover) and App Check, with layered Makise Kurisu & Frieren animated sprite faces (blink, gaze, voice-level lip-sync), 6 emotional moods (`CALM`, `SHY`, `ANGRY`, `HAPPY`, `SAD`, `SLEEPY`), structured actions (screen launch, gacha token rewards, persona switching, TV triggers), Android `TextToSpeech` voice output, and `SpeechRecognizer` voice input.
- **Chrono Analog Radar**: Live analog sweep clock over cosmic backdrop, interactive constellation Radar with Wi-Fi signal North beacon, 16-band radial music visualizer ring, and solar sunrise/sunset readout.
- **Quantum Volume Calibration**: 10 Steins;Gate lore questions paired with non-linear & Simpson's rule integration formulas mapped to `AudioManager.STREAM_MUSIC`.
- **Future Gadget Lab Members**: 8 member profiles with interactive Easter eggs for Kurisu (voice wake key & passcode change), Okabe (token/mood admin), Mayuri (mood reward scaling), Daru (SR card-to-wallpaper exchange), and Luka (YouTube pool & auto-open toggle).
- **Wibu Laws Gacha & Archive**: 37 collectible cards (`N`/`R`/`SR`/`SSR`/`UR`), rotating magic-circle summon altar (x1 / x8 pulls), daily rewards & UR rate-up, 3-duplicate merging, and direct card review with Amadeus.
- **Smart Home MQTT Hub**: Pure-Kotlin MQTT 3.1.1 TCP client for `io.adafruit.com` (`dzes/feeds/MyHome` & `YourHome`), 4 relay switches (`w0..w3`), `FX MODE`, `ALL LED`, `SYNC`, and `MoodEvents.onAngryExit` safety shutoff.
- **Music Spectrum Player**: Built-in synthesized chiptune WAV tracks plus zero-permission Storage Access Framework (`audio/*`) import, 16-band spectrum display, seekbar, and `ALL`/`ONE`/`SHUF` repeat modes.
- **TV DIAL & Wake-on-LAN / System Config**: LAN SSDP/DIAL TV discovery, Wake-on-LAN magic packets, YouTube pool management, display brightness/invert settings, and JSON config export/import.

## Optional Secrets Configuration
Gemini AI runs through Firebase AI Logic with App Check attestation and requires no API key. Optional third-party integrations can be configured via the **Secrets panel in AI Studio** (never commit `.env` or add keys to `local.properties`):
- `MQTT_KEY`: Adafruit IO key for Smart Home relays
- `TV_IP` / `TV_MAC`: LAN TV IP and MAC address for DIAL & Wake-on-LAN
- `YT_API_KEY`: YouTube Data API v3 key for automatic TV video pool refills
