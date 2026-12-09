# FG#11 Amadeus OS (Ver 4.2)

> *"The Steins;Gate inspired AI Control Hub & Mad Scientist Operating System on ESP32 CYD."*

---

## 📌 Project Overview

**FG#11 Amadeus OS** is a custom micro-OS built for the **ESP32-2432S028 (Cheap Yellow Display / CYD)**. Moving beyond generic smartwatch/smart-home hubs, FG#11 focuses on authentic immersion into the *Steins;Gate* universe. It centers around an interactive **Amadeus AI (Makise Kurisu)** animated core, real-time smart home telemetry via Adafruit IO MQTT, sci-fi environmental sensors (WiFi RSSI Compass / Analog Radar), and reactive emotional automation.

---

## 📜 Version History & Worldline Timeline

### 🟢 Ver 1.0 — *The Spark*
* **Origin:** Conceived right after finishing the FG#10 project to display short anime clips on a budget diorama.
* **Hardware:** Selected ESP32 CYD ($10 display + ESP32 combo) as the core platform.
* **Milestone:** Initial repository setup and low-level display initialization.

### 🟡 Ver 1.1 — *Architecture & REST Integration*
* **Fixes & Refactoring:** Resolved touch-controller crash issues on the CYD hardware.
* **OOP Rewrite:** Transitioned from a monolithic draft to a modular, object-oriented framework (`BaseScreen`, `uiManager`).
* **AI Core:** Integrated Gemini REST API, establishing the project's direction as a lightweight **MiniOS**.

### 🔴 Ver 1.129848 — *The Beta Worldline Shift (S;G 0)*
* **Identity Solidified:** Officially named **Amadeus OS**, declaring the AI Core as the soul of FG#11.
* **Live Protocol:** Upgraded from REST to **Gemini Live API via Raw WebSockets**.
* **Memory Limits:** Overcame severe ESP32 memory constraints and network handshakes to achieve the first successful real-time connection with Amadeus.

### 🟣 Ver 2.0 — *Optimization & Sound Engine*
* **Collaborative Refactoring:** Replaced heavy libraries with a custom, ultra-lightweight WebSocket client.
* **Heap Tuning:** Optimized memory layout to maintain a high `maxAlloc` heap block, ensuring stable dual-stream text and `mockAudio` rendering.
* **UI Foundation:** Solidified the non-blocking execution loop for rendering LVGL UI alongside active network tasks.

### 🔵 Ver 2.1 — *The Mad Scientist Awakening*
* **Identity Reset:** Scrapped generic, academic smart-home screens that diluted the project’s character.
* **Atmospheric Features:** Replaced standard widgets with raw sci-fi aesthetics, experimental math formulas (Steins;Gate Volume Quest), and kinetic touch gestures.

### 🌌 Ver 3.0 — *Amadeus Core & Smart Home Hub*
* **Amadeus Avatar Centerpiece:** Separated `AmadeusScreen` from generic `AIChat`, making the animated Kurisu avatar the primary system hub.
* **Smart Home Control Hub:** Dual-way state synchronization over Adafruit IO MQTT (`dzes/feeds/YourHome` state monitoring & `dzes/feeds/MyHome` command dispatch).
* **Kinetic & Mood Automation:** 
  * Integrated **WiFi Compass / Analog Radar** for signal direction finding.
  * **Mood = Angry Reaction:** Automatically kills all active lights/relays and disables manual FX, triggers a glitch effect, and drops the UI into a `CONNECTING...` dazed camera state.
* **Hardware Integration:** Double-tap gesture processing and prepared INMP441 audio input channels.

### 🪟 Ver 3.1 — *Platform Layer & Desktop Widget*
* **`FgPlatform` layer:** Hardware access (`FgStorage` replacing direct `Preferences` use, timing, FreeRTOS/`esp_timer` shims) now sits behind a thin platform interface, so UI code no longer depends on ESP32 headers.
* **Native simulator:** A PlatformIO `native` environment (SDL2, MSYS2 on Windows) runs the real LVGL UI on a PC — starting with `AnalogScreen` — for fast iteration without flashing. Enlarged `LV_MEM_SIZE` on PC (64-bit pointers exhausted the 32 KB pool).
* **Windows widget mode (`--widget`):** Borderless, transparent (layered alpha), always-on-top, no taskbar icon, drag anywhere, remembers its position, single instance, optional start with Windows (`WinStartup`).

### 🔊 Ver 3.2 — *Sound Engine Tuning*
* **DAC rate measurement:** The real DAC sample rate is measured at boot and the resampler follows the *measured* rate (fixes audio playing too fast and the "deep male voice" pitch error); ring consumption now counts samples the driver actually loaded.
* **Cleaner output:** Low-pass filter against aliasing when downsampling (44.1 kHz MP3 → 24 kHz), optional TPDF dither / noise shaping for the 16→8-bit DAC step (`SPK_DITHER`, `SPK_LPF` toggles), and a pre-buffer after every ring underrun so network jitter no longer cuts the voice.
* **Stability:** Removed `printf` from the 2 KB `SpkFeed` task stack (crash fix).
* **Per-machine tuning:** `include/UserConfig.local.h` (git-ignored) overrides `SPK_VOLUME_DEF`, `TFT_BL_PWM_HZ` and animation timings without merge conflicts; backlight PWM frequency is configurable to keep switching noise out of the speaker circuit.

### 🎞️ Ver 3.3 — *Amadeus Animation System*
* **Per-set animation styles:** Each mood/frame set picks a style from the `kStyle` table — natural blink (fast close, slow reopen, random gaps), mouth flap, loop, or `ANIM_SEQ` (idle 2.5–4.5 s then play a short clip from the source GIF).
* **Frame tables:** One 2-D table `amadeus_*_frames[mood][frame]` (legacy 1-D arrays removed); moods without art fall back to set 0 with the same clamp rule everywhere.
* **Frame tooling (companion scripts):** GIF → avatar PNG crop, PNG set → LVGL RGB565 arrays with de-duplication, default dimming and a configurable `--max-frames`.

### 📡 Ver 3.4 — *Live Link Stability*
* **Non-blocking uplink:** Mic frames are only written when the TCP send buffer has room (no more 30 s TLS write stalls); speaker playback is sliced into ~20 ms pieces with the mic queue drained in between.
* **Mic in the WebSocket task:** The Amadeus mic loop now runs as `micStep()` inside `AI_WS_Task` (same model as AIChat) instead of a separate task; the speech pre-roll flush no longer overflows the 8-slot uplink queue.
* **Smarter VAD:** Noise-adaptive threshold (×2.2), 900 ms hold, ≥ 3 consecutive voiced chunks to open the valve and ≥ 500 ms of voice before waiting for a reply — short noises no longer bounce the state between USER and THINK. Barge-in is disabled by default (`BARGE_IN_ENABLE 0`); the mic valve closes while the AI speaks.
* **Session handover:** Leaving the screen keeps the Gemini session alive for 2 s so Amadeus ↔ AIChat switches reuse it (listen-mode sessions use a different setup frame and still reconnect). `MIC_SETTLE_MS` reduced to 1 s.
* **Config import fix:** JSON nesting limit raised to 24, so a config exported to SD can be loaded back (`TooDeep` error).
* **Housekeeping:** Debug and diagnostic serial output removed; long `printf` lines and `String` concatenation in logs replaced to avoid transient heap allocations.

### 🧩 Ver 3.5 — *Layered Avatar & Lip-Sync*
* **Base + patches:** The avatar is now one static base image plus small eye patches and mouth patches (`scripts/patchify_amadeus_frames.py`). Frame data drops from ~525 KB to ~85 KB of flash, and each frame change redraws only a few KB.
* **Voice-driven mouth:** Four mouth levels (closed + three drawn open shapes) follow the AI voice level (`AICore::voiceLevel()`): open instantly, close step by step. Thresholds are overridable (`AMADEUS_MOUTH_T1/T2/T3`, `AMADEUS_MOUTH_CLOSE_MS`).
* **Status:** Needs on-device validation (mouth position `--mouth cx,cy,w` and thresholds may need tuning for each artwork).


### 🚩 Ver 4.0 — *UI System Restructure (milestone after Amadeus)*
* **Screens only manage themselves:** `BaseScreen` and its subclasses now own just the status bar (`showStatusBar`, `statusBarItems`) and custom gestures (`gestureMask`, `doubleTapClock`, `onDoubleTap`). The legacy `allowGestures()`, `allowIdleToAnalog()` and `useThemeBackground()` virtuals are removed.
* **UIManager owns the policy:** one table, `UI_SCREEN_POLICY`, decides per screen whether it idles to the Analog clock (and dims), whether it gets the time-of-day background, and whether it keeps the background voice-key listening session (replaces `UI_VOICE_SCREENS`). Only screens that differ from the default (idle, themed, no voice) have a row; a new screen needs one only if it deviates.
* **`TerminalWidget`:** the scrolling-text terminal moved into `src/UI/Widgets/` (a `UiWidget` that wraps `ConnectTerminal` + a label with a `TerminalCfg`). HOME (two-line colored ticker) and AMADEUS (CONNECTING setup-JSON terminal) now build it the same way: `build` / `setSource` / `setActive` / `tick` / `destroy`.
* **Status:** Refactor preserves the previous behavior of every screen; needs on-device validation.

### 📺 Ver 4.1 — *TV Control via DIAL*
* **`TvCtrlerEx`** (now `src/Apps/`): Amadeus can turn on the LG 43UN7000PTA (a "Simple Smart" TV, not webOS) and open/close YouTube through the AI tool `tv_control` (`open_youtube`, `close_youtube`, `power_on`). The tool runs in its own short-lived background task, so the Gemini WebSocket task is never blocked.
* **How it talks to the TV:** SSDP finds the DIAL service (the TV is recognised by the MAC in its `WAKEUP` header, so other DIAL devices such as phones are ignored), then `POST <Application-URL>/YouTube` opens the app. The DIAL port changes at every TV boot, so it is looked up every time. If the TV's IP changes (DHCP) the new IP is saved to NVS.
* **Wake-on-LAN:** if the TV does not answer, a magic packet is sent to its MAC and the command is retried for up to 45 s. Needs "Wi-Fi TV On" enabled on the TV.
* **Secrets template:** `include/secrets.h.example` lists every key/option (Gemini key, prompt, MQTT, TV, YouTube API); copy it to `include/secrets.h` (git-ignored).
* **Config:** NVS namespace `tv` (`ip`, `mac`), defaults `TV_IP` / `TV_MAC` (override in `secrets.h`). `scripts/tv_probe.py` shows which ports and DIAL services a TV exposes.
* **Limits:** DIAL has no volume, power-off or key presses, so "press OK on the first tile" is not possible (would need an IR transmitter). After updating the prompt/tools run `cfg reset` so the saved setup picks up `tv_control`. Not compiled or tested on the board.

### 🗂️ Ver 4.2 — *Apps Layer & YouTube Pool (Current)*
* **Wibu gacha (`SummonScreen`):** the summoning circle is now a gacha for the cards in `assets/wibu_laws_v2.json` (parts 1-5 = N, R, SR, SSR, UR; per-card `"rarity"` overrides). `scripts/make_wibu_laws.py` generates `src/data/WibuLawsData.{h,cpp}`; adding a card = add it to the JSON and re-run the script (ID = chapter number, so saved data survives reordering). All colors, rates, costs and effect strengths are macros in `src/data/WibuLaws.h`.
  * **`WibuGachaEx`** (`src/Apps/`, no UI): tokens (start 20000, -200 per pull, NVS), daily bonus (first Summon visit per local day: +400 tokens + 1 random card), rates N 60.5 / R 24 / SR 10 / SSR 4 / UR 1.5 % (80 % of UR goes to the daily rate-up UR), pull pools (UR 1 copy per card, SSR 2, SR 4, R 8, N 16; a UR pull refills all pools), merge 3 identical cards into 1 random card of the next rarity, owned cards saved by ID.
  * **UI:** tap the ring = x1, hold = x8; results overlay (x1 large card, x8 tiles) with x1 / x8 / OK buttons; hold any card = send it to Amadeus for review (`AmadeusManager::queueIntro`); tap the `[UR]: n` / `[SSR]: n` ... counters under the rate-up label (top right) = Cards page (two cards per screen; swipe or the `<` `>` buttons turn the page; tap a card with 3+ copies = merge ALL its copies at once (up to 8 merges, result shown like a pull); hold any card = send to Amadeus; global edge gestures are disabled there). The large card is a compact portrait card (200×172 in the results, 156×172 on the Cards page) with the avatar inset on the left by rarity (N Mayuri, R Luka, SR Faris, SSR Moeka, UR Kurisu; `WIBU_RARITY_AVATAR_MEMBER_ID`), text on the right. UR gets a red light burst with a second shock wave, also when a merge produces a UR. Any touch cancels the boot auto-leave to `AMADEUS`.
* **More moods + mood events:** `src/AmadeusAI/AmadeusMoods.h` is now the single mood list (name, avatar image set, badge tag, color): calm, shy, angry, plus happy, sad, sleepy (new moods reuse the calm/shy art, only the badge differs). `MoodEvents` has `onAngryExit`, `onExit(mood)` and `onChange(from, to)`. `WibuGachaEx::registerHooks()` turns them into tokens (all values are macros in `src/data/WibuLaws.h`): leave while angry -20, leave while sad -10, leave while happy +10, angry → not angry +30 (making up), sad → happy/shy +20 (cheered up), becoming happy +5. Rewards are capped at 100 tokens/day (needs a valid clock); penalties never push tokens below 0.
* **`give_tokens` tool:** Amadeus can gift 1-50 gacha tokens (`WIBU_AI_TOKENS_MAX`), once per reply. The tool only queues the amount (`WibuGachaEx::postTokens`, atomic); the UI task applies it and saves NVS. After flashing, run `cfg reset` so the new prompt line is used.
* **Lab member avatars:** `scripts/make_lab_avatars.py assets/<8-panel image>.png` cuts the 8 numbered panels into 52×174 indexed 8-bit avatars, 256 colors, darkened with gamma 1.35 for the CYD panel (`src/data/SteinsGate/LabAvatars.{h,cpp}`, ~80 KB flash; `--colors 16` = ~37 KB but tints shift, avatar i = member id i+1). `LabMembersScreen` shows the portrait on the left (accent-colored border) and the name/profile cards on the right.
* **Avatar taps in `LabMembersScreen`:** the old "hold the card to set the key" hint is gone. Tap the avatar instead (no passcode when entering the screen any more; only **Okabe** and **Kurisu** ask for it after the tap): **Kurisu** edits the voice key (avatar border turns green once a key is set); **002 Mayuri** sets the mood-reward scale (0-300 %) and the daily cap of tokens earned from Amadeus' moods (saved in NVS, penalties unchanged); **hold 001 Okabe** (passcode) to view/edit the gacha NVS values (tokens, daily-claim day, today's mood gain); **003 Daru** wants a random SR law card each time the screen is opened - trade one copy and the wallpaper becomes `ahri_10` until the next sunrise/sunset (rewards per rarity: `WIBU_DARU_REWARD` in `data/WibuLaws.h`, only SR is wired so far).
* **Two-phase background:** `UIManager` now only has day and night, split by the real sunrise/sunset (`TimeManager`): night = `cosmic_vibrant_deep_space`, day = the plain `UITheme` default. `UIManager::setWallOverride()` replaces the wallpaper until the phase changes.
* **Vietnamese font:** `src/UI/vietnamese_font.c` is generated by `scripts/make_vietnamese_font.py` (Pillow/FreeType): DejaVu Sans Condensed 12 px, 4-bit anti-aliased, line height 16 (was 14 px, 1-bit, line height 19) - smaller and crisper, ~9 KB of bitmap. Options: `--ttf`, `--size`, `--bpp`, `--boost` (<1 = bolder strokes), `--preview out.png`. The character set is read from the existing font file.
* **Boot flow:** `BOOT` → `STEINS_GATE` (world lines) → `AMADEUS`. The YouTube ID pool loads in the background (`YouTubeEx::bootCheck`, task `YtBoot`); nothing on the boot path waits for it. `YouTubeEx` still exposes `bootState()` / `bootPending()`.
* **Boot animation:** after the progress bar fills, `BootScreen` plays the logo GIF (`assets/startup.gif`) centered on a black screen, then switches to the next screen and destroys the animation with the boot screen. Generated by `scripts/make_boot_anim.py` into `src/UI/BootAnim.{h,cpp}`: 30 frames, 160×90, shared 16-color 4-bit palette, each frame only its non-black bounding box (~58 KB flash, no RAM decoding).
* **`src/Apps/` (new):** feature modules moved out of `src/System/` and renamed with the `Ex` suffix instead of `Manager`: `MusicManager` → `MusicEx`, `SmartHomeManager` → `SmartHomeEx`, `TvController` → `TvCtrlerEx`. `src/System/` keeps the platform services (WiFi, SD, time, tasks, MP3 player). Behavior is unchanged.
* **Indexed images:** `scripts/indexify_images.py --amadeus src/UI/AmadeusFrames.cpp` picks the smallest lossless indexed format per image (base 53.8 → 27.9 KB, total Amadeus frames 87.7 → 56.7 KB flash; pixels are bit-identical). Pipeline order: `make_amadeus_frames.py` → `patchify_amadeus_frames.py` → `indexify_images.py` → `transparent_amadeus_base.py` (optional, see below). Optional `--wall file.c` quantizes a wallpaper to 256 colors (−72 KB, lossy ~42 dB PSNR).
* **Transparent Amadeus base:** `scripts/transparent_amadeus_base.py` cuts the character out of the base image with OpenCV GrabCut and turns the background into a free palette entry with alpha 0 (same flash size, no new bytes). The eye/mouth patches lie fully inside the opaque area. Re-running `make_amadeus_frames.py` → `patchify` → `indexify` restores the opaque background; run the script again afterwards. `--preview out.png` shows the result on a checkerboard.
* **`YouTubeEx` (split out of `TvCtrlerEx`):** owns the YouTube Data API and the video-ID store. `TvCtrlerEx` just asks it for one `videoId` per "open YouTube".
* **NVS pool / used (50 IDs per refill):**
  1. *Check the store:* `pool` (unused IDs) is read from NVS. If it still has IDs there is **no WiFi/TLS for the refill**: `nextVideoId()` only *peeks* at the first ID. If the pool is empty, exactly one API request (`maxResults=50`) is made.
  1b. *Use it only on success:* once the TV is reachable, `checkExists()` asks YouTube oEmbed (one short TLS request, skipped when heap is short) - a 404 means the video is gone, so the ID is deleted from the pool (`dropId`) and the next one is tried (up to 4). When the TV accepts the `v=<id>` launch, `markUsed()` moves the ID to `used`. If the TV refuses the parameter, only the YouTube home page is opened and the ID stays in the pool.
  2. *Filter duplicates:* IDs already in `used` (or already in the pool) are skipped, new ones go to the pool. If the pool ends up with fewer than 10 IDs, page 2 is requested (`nextPageToken`). TLS is closed right after each request to give the heap back to Gemini.
  3. *Smart reset:* when `used` grows past 50, the oldest IDs are dropped.
* **Fallback:** without `YT_API_KEY`, with too little heap (< 60 KB contiguous, e.g. during a Gemini session) or on network errors, `YT_FALLBACK_IDS` (a short built-in list) is used for that turn, so something still plays. A boot-time check (`YouTubeEx::bootCheck`) refills an empty pool once WiFi and time are stable, before a Gemini session needs the heap.
* **Secrets:** `YT_API_KEY`, `YT_QUERY` (URL-encoded search, default "cải lương"; the old `TV_YT_QUERY` still works), `YT_FALLBACK_IDS`. See `include/secrets.h.example`. NVS namespace `ytpool` (`pool`, `used`).
* **Task table:** `src/System/TaskConfig.h` is now the single place for every FreeRTOS task (core / priority / stack). The stray `TASK_*` macros in `SmartHomeEx.h` / `TvCtrlerEx.h` and the hard-coded numbers in `YouTubeEx.cpp` moved there (new `TASK_TVCTRL_*`, `TASK_YTBOOT_*`), and the unused `AmadeusMic` entry (the mic now runs inside `AI_WS_Task`) was removed.
* **Status:** pool/used/page-2 logic was checked with a host test using a fake NVS and fake HTTPS responses; not compiled or tested on the board.

---

## 🧠 AI Flow (Gemini Live)

Flow diagrams of everything between the microphone, Gemini Live and the screen. They follow the code (`AICore`, `AmadeusManager`, `AIChatManager`, `TaskManager`, `TvCtrlerEx`), not a design wish-list. Constants are the defaults in the source.

### 1. Big picture: who runs where

```mermaid
flowchart LR
    subgraph HW["Hardware"]
        MIC["INMP441 mic (I2S RX)"]
        SPK["Speaker (I2S TX / DAC)"]
    end
    subgraph C1["Core 1 - UI_Task (10 ms)"]
        UI["UIManager + screens<br/>AmadeusScreen / AIChatScreen / HOME"]
    end
    subgraph C0["Core 0 - AI_WS_Task (WS every 5 ms, mic every 20 ms)"]
        POLL["AICore::pollWebSocket<br/>connect, read frames, keep-alive, ping"]
        MICSTEP["AmadeusManager::micStep<br/>AIChatManager::pollMicrophone"]
    end
    subgraph BG["Short-lived background tasks (core 0)"]
        TV["TvCtrl: TvCtrlerEx (DIAL + Wake-on-LAN)"]
        YT["YouTubeEx: video ID pool in NVS<br/>(TLS only when the pool is empty)"]
    end
    CFG[("AIConfig<br/>setup frame: NVS / SD / secrets.h")]
    G(("Gemini Live<br/>WebSocket over TLS"))

    MIC -->|"PCM 16 kHz"| MICSTEP
    MICSTEP -->|"queue 8 x 512 B"| POLL
    POLL <-->|"JSON frames + base64 audio"| G
    POLL -->|"PCM 24 kHz, 960 B slices"| SPK
    POLL -->|"mood, screen request, captions, voice level"| UI
    UI -->|"start / stop session, mute"| MICSTEP
    CFG --> POLL
    POLL -->|"tool tv_control"| TV
    TV -->|"HTTP + UDP in the LAN"| LGTV["LG TV"]
    YT -->|"HTTPS, only when pool is empty"| YAPI["YouTube Data API"]
    TV -->|"1 videoId per open"| YT
```

Only one task (`AI_WS_Task`) touches the TLS socket. The mic code only pushes audio into a small queue; encoding and writing happen in the poll step, so TLS writes never race.

### 2. Session lifecycle (connection to Gemini)

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Wanted: "beginAudioStreamSession() (screen opens)"
    Wanted --> Connecting: "wsEnabled, retry gap passed"
    Connecting --> Connecting: "TLS or handshake failed, wait 5 s"
    Connecting --> SetupSent: "TLS + WebSocket handshake ok, send setup frame"
    SetupSent --> Ready: "server sends setupComplete"
    Ready --> Ready: "keep-alive silence + ping every 3 s"
    Ready --> Connecting: "server close / read error / config changed"
    Ready --> Holding: "closeSession() and no screen uses it"
    Holding --> Ready: "another screen starts within 2 s (reuse)"
    Holding --> Idle: "2 s passed, sessionTeardown()"
    Wanted --> Idle: "closeSession() before connected"
    note right of Holding
        Listen-mode sessions skip Holding
        (different setup frame): closed at once.
    end note
```

- **Setup frame**: model, system prompt (per persona), tool declarations, transcription flags. Built by `AIConfig` (defaults from `secrets.h` + `AITools.h`, or the copy saved in NVS; `cfg reset` re-reads the defaults).
- **TLS warm-up** (removed): `AICore` no longer does a throw-away TLS connect at boot, and no longer waits for YouTube before TLS work.
- A config change bumps `AIConfig::version()`, which drops and reconnects the session with the new setup frame.

### 3. Amadeus state machine (what the avatar shows)

```mermaid
stateDiagram-v2
    [*] --> CONNECTING
    CONNECTING --> LISTEN: "WS ready + 1 s settle (MIC_SETTLE_MS)"
    LISTEN --> USER: "3 loud chunks in a row (VAD)"
    USER --> THINK: "silence > 900 ms and voiced >= 500 ms"
    USER --> LISTEN: "silence > 900 ms but voiced < 500 ms (noise)"
    THINK --> TALK: "Gemini audio arrives"
    THINK --> LISTEN: "no reply after 12 s"
    TALK --> LISTEN: "AI stops speaking (turnComplete + tail)"
    LISTEN --> MUTED: "user taps avatar"
    TALK --> MUTED: "user taps avatar"
    MUTED --> LISTEN: "tap again"
    LISTEN --> NOMIC: "mic returns only zeros for 4 s"
    NOMIC --> LISTEN: "signal returns"
    LISTEN --> CONNECTING: "connection lost"
    USER --> CONNECTING: "connection lost"
    THINK --> CONNECTING: "connection lost"
    TALK --> CONNECTING: "connection lost"
```

Barge-in (talking over the AI) exists in the code but is **off** (`BARGE_IN_ENABLE 0`): while the AI speaks, mic chunks go only into the pre-roll ring buffer.

### 4. Uplink: one `micStep()` (every 20 ms)

```mermaid
flowchart TD
    A["micStep()"] --> B{"taskAlive?"}
    B -- no --> Z["return"]
    B -- yes --> C{"running? (stop() not requested)"}
    C -- no --> C1["stop mic, free buffers, taskAlive=false"]
    C -- yes --> D{"buffers allocated?"}
    D -- no --> D1["malloc chunk + pre-roll ring; retry next step<br/>NOMIC after 6 s without RAM"]
    D -- yes --> E{"AICore connected (setupComplete)?"}
    E -- no --> E1["mic off, state CONNECTING"]
    E -- yes --> F{"muted?"}
    F -- yes --> F1["mic off, state MUTED (or TALK while AI speaks)"]
    F -- no --> G{"1 s settle passed?"}
    G -- no --> Z
    G -- yes --> H["start mic if off; read 1 chunk (32 ms)<br/>level = mean |sample|, peak -> micLevel for the UI"]
    H --> I{"AI speaking?"}
    I -- yes --> I1["store chunk in pre-roll ring only<br/>state TALK (barge-in disabled)"]
    I -- no --> J["VAD: threshold = max(450, noise x 2.2)"]
    J --> K{"chunk louder than threshold?"}
    K -- no --> K1["learn background noise<br/>valve closed: keep chunk in ring<br/>valve open: chunk is still sent"]
    K -- "yes, 3 in a row" --> L{"valve open?"}
    L -- no --> L1["open valve, flush pre-roll (about 190 ms) with sendAudioChunkWait"]
    L -- yes --> M["sendAudioChunk -> queue"]
    L1 --> M
    K1 --> N
    M --> N{"silence > 900 ms since last voice?"}
    N -- no --> O["state USER / LISTEN"]
    N -- yes --> P["close valve: send audioStreamEnd<br/>voiced >= 500 ms ? THINK : LISTEN"]
```

Only speech is sent (`AMADEUS_SEND_ONLY_SPEECH 1`): silence costs no bandwidth, and `audioStreamEnd` makes the server answer at once.

### 5. Downlink: one frame from Gemini

```mermaid
flowchart TD
    R["pollWebSocket: up to 8 frames per tick"] --> F["wsProcessOneFrameLocked"]
    F --> T{"opcode"}
    T -- "close 0x8" --> T1["echo close, drop session, reconnect in 5 s"]
    T -- "ping 0x9" --> T2["reply pong"]
    T -- "data" --> S{"whole message <= 2047 B?"}
    S -- yes --> H["handleLiveMessage(JSON, filtered)"]
    S -- "no (big audio)" --> ST["stream scan: find 'data', decode base64 on the fly<br/>tail of the message (transcript, turnComplete) parsed after"]
    ST --> PLAY
    H --> H1{"content"}
    H1 -- setupComplete --> RDY["isLiveReady = true"]
    H1 -- toolCall --> TC["run tool, then ALWAYS send a toolResponse with the real status (ok / started / busy / error)"]
    H1 -- outputTranscription --> CAP["caption + chat text (transcriptAdd)"]
    H1 -- interrupted --> INT["flush speaker, drop pending audio"]
    H1 -- "modelTurn inlineData" --> PLAY["livePlay: 960 B slices to speaker<br/>after each slice: aqDrain(2) sends queued mic audio"]
    H1 -- turnComplete --> TURN["flush transcript, turnSeq++, speaker tail 350 ms"]
```

`livePlay` is silent in listen mode, and while a session is only being held for the next screen. It also computes `voiceLevel` (0..100), which drives the lip-sync mouth patch.

### 6. Tools: how a spoken request becomes an action

```mermaid
sequenceDiagram
    actor U as User
    participant M as Mic + VAD
    participant G as Gemini Live
    participant A as AICore (AI_WS_Task)
    participant UI as AmadeusManager / UIManager
    participant T as TvCtrlerEx (TvCtrl task)
    participant TV as LG TV

    U->>M: "Mo YouTube di" (speech)
    M->>G: audio chunks, then audioStreamEnd
    G-->>A: toolCall set_expression(mood)
    A->>A: ai_mood = mood
    A-->>G: toolResponse ok
    G-->>A: toolCall tv_control(open_youtube)
    A->>T: request(OPEN_YOUTUBE), returns at once
    A-->>G: toolResponse started (busy / unknown_action / tv_unavailable if refused) + previous result
    G-->>A: audio reply + turnComplete
    A->>U: speaker plays the reply
    T->>TV: SSDP find (match MAC), GET LOCATION, POST /apps/YouTube v=ID
    Note over T,TV: no answer: Wake-on-LAN, retry up to 45 s
    G-->>A: toolCall open_screen(screen)
    A->>UI: screen request + turn number
    UI->>UI: wait until AI finished and speaker silent 1 s (max 20 s)
    UI->>UI: switch screen
```

| Tool | Handler | Effect |
|---|---|---|
| `set_expression(mood)` | `AICore` stores the mood index | avatar expression, held 20 s then back to neutral |
| `open_screen(screen)` | request stored in `AICore`, executed by `AmadeusManager::pollScreenSwitch()` through `UIManager` | screen change **after** the AI finishes speaking |
| `tv_control(action)` | `TvCtrlerEx::request()` starts a short background task | `open_youtube`, `close_youtube`, `power_on` |

The enum values of each tool are generated from the X-macro lists (`AMADEUS_MOOD_LIST`, `AMADEUS_SCREEN_LIST`, `TV_ACTION_LIST`), so adding an item in one list updates the declaration sent to Gemini and the handler together.

### 7. Background voice-key listening

```mermaid
flowchart TD
    S["UIManager.switchScreen(HOME or LAB_MEMBERS)"] --> K{"voice key saved<br/>and no music playing?"}
    K -- no --> X["no background session"]
    K -- yes --> L["AmadeusManager.startListen(key)"]
    L --> LS["Session with the LISTEN setup frame:<br/>silent listener prompt, only tool open_screen(amadeus), speaker muted"]
    LS --> W["mic + VAD stream speech to Gemini"]
    W --> Q{"Gemini hears the key phrase?"}
    Q -- no --> W
    Q -- yes --> OS["toolCall open_screen(amadeus)"]
    OS --> CL["background session closed at once (listen mode never held)"]
    CL --> AM["AmadeusScreen opens a normal session (full setup frame)"]
    S2["leaving a listed screen"] --> ST["voiceStop(): close session, free TLS heap"]
```

Switching between a listen session and a normal one always reconnects, because the two use different setup frames.

### 8. AIChat screen (push-to-talk and text)

```mermaid
flowchart TD
    E["Enter AIChat screen"] --> B["beginAudioStreamSession"]
    B --> RD{"setupComplete?"}
    RD -- no --> RD
    RD -- yes --> I(("CHAT_IDLE"))
    I -- "tap MIC" --> LI["CHAT_LISTENING: start mic, open valve<br/>pollMicrophone sends every chunk"]
    LI -- "tap MIC again" --> PR["CHAT_PROCESSING: stop mic, audioStreamEnd"]
    PR -- "turnComplete" --> I
    PR -- "20 s without turnComplete" --> I
    LI -- "connection lost" --> I
    I -- "type text + send" --> TX["sendTextMessage"]
    TX --> PR
    PR -.->|"transcript flushed"| CH["checkAIResponse(): show text, save history"]
    I -- "leave screen" --> CS["closeSession(): hold 2 s, then teardown"]
```

AIChat is the simpler sibling of Amadeus: manual start/stop instead of VAD, and the answer is shown as chat text instead of a live caption. Both share the same `AICore` session and queue.

### 9. YouTube video-ID pool (`YouTubeEx`)

```mermaid
flowchart TD
    A["tv_control(open_youtube)"] --> B["TvCtrlerEx task asks YouTubeEx.takeVideoId()"]
    B --> C{"pool in NVS has IDs?"}
    C -- yes --> P["pop 1 ID (no WiFi / TLS)"]
    C -- no --> D{"API key + WiFi + time + heap >= 60 KB?"}
    D -- no --> FB["fallback list (not stored in used)"]
    D -- yes --> R1["TLS: 1 request, maxResults=50<br/>close TLS"]
    R1 --> F["drop IDs already in used or pool,<br/>push new IDs into pool"]
    F --> G{"pool < 10 and nextPageToken?"}
    G -- yes --> R2["TLS: page 2 request, close TLS"] --> F2["filter again"] --> S
    G -- no --> S{"pool empty?"}
    S -- yes --> FB
    S -- no --> P
    P --> U["move ID to used"]
    U --> T{"used > 50?"}
    T -- yes --> X["drop oldest IDs"] --> W
    T -- no --> W["save pool + used to NVS"]
    W --> V["DIAL: POST /apps/YouTube with v=ID"]
    FB --> V
```

At boot, `YouTubeEx::bootCheck()` runs the refill path once in the background when the pool is empty (after WiFi is stable for 8 s and time is synced); with a non-empty pool it does nothing.

## 🧱 UI Class Diagram

The UI has three layers: **Shell** (`UIManager`, `StatusBar`, `BaseScreen`), **Screens** (one class per app screen) and **Widgets** (reusable pieces, no virtual functions). Screens talk to the AI and the apps only through singletons, so they never own a session or a task.

### 10. Classes: shell, screens, widgets

```mermaid
classDiagram
    direction TB

    class UIManager {
        <<singleton>>
        -BaseScreen* current_screen
        -AppScreenType current_type
        -AppScreenType history[8]
        +begin()
        +switchScreen(type, record)
        +goBack()
        +handleGesture(dir)
        +tick()
    }
    class UI_SCREEN_POLICY {
        <<table>>
        idleToAnalog
        themeBackground
        voiceListen
    }
    class StatusBar {
        <<singleton>>
        +setVisible(bool)
        +setItems(SI_* mask)
        -refresh() lv_timer
    }
    class BaseScreen {
        <<abstract>>
        #lv_obj_t* screen_obj
        +build(parent)* 
        +tick()
        +destroy()
        +showStatusBar() bool
        +statusBarItems() uint8
        +gestureMask() uint8
        +doubleTapClock() bool
        +onDoubleTap() bool
    }

    class AmadeusScreen
    class AIChatScreen
    class BootScreen
    class HomeScreen
    class AnalogScreen
    class SteinsGateScreen
    class MusicScreen
    class VolumeScreen
    class SmartHomeScreen
    class ConfigScreen
    class LabMembersScreen
    class SummonScreen

    class UiWidget {
        <<base, no vtable>>
        #lv_obj_t* box
        #attach(parent, anchor, dx, dy)
        +destroy()
    }
    class TerminalWidget
    class RadarWidget
    class VisualizerWidget

    UIManager "1" --> "0..1" BaseScreen : creates / destroys
    UIManager ..> UI_SCREEN_POLICY : reads
    UIManager ..> StatusBar : setItems / setVisible
    BaseScreen <|-- AmadeusScreen
    BaseScreen <|-- AIChatScreen
    BaseScreen <|-- BootScreen
    BaseScreen <|-- HomeScreen
    BaseScreen <|-- AnalogScreen
    BaseScreen <|-- SteinsGateScreen
    BaseScreen <|-- MusicScreen
    BaseScreen <|-- VolumeScreen
    BaseScreen <|-- SmartHomeScreen
    BaseScreen <|-- ConfigScreen
    BaseScreen <|-- LabMembersScreen
    BaseScreen <|-- SummonScreen

    UiWidget <|-- TerminalWidget
    UiWidget <|-- RadarWidget
    UiWidget <|-- VisualizerWidget
    AmadeusScreen *-- TerminalWidget : CONNECTING terminal
    HomeScreen *-- TerminalWidget : scrolling text
    AnalogScreen *-- RadarWidget
    AnalogScreen *-- VisualizerWidget
```

`UIManager::switchScreen()` builds the new screen, applies the `UI_SCREEN_POLICY` row for it (idle → Analog dimming, themed background, background voice listening) and tells `StatusBar` which items to show. `BootScreen` now owns a small frame animation (`BootAnim`) that is destroyed with it.

### 11. Who each screen talks to

```mermaid
flowchart LR
    subgraph UI["UI screens"]
        AM[AmadeusScreen]
        AC[AIChatScreen]
        BO[BootScreen]
        MU[MusicScreen]
        SH[SmartHomeScreen]
        VO[VolumeScreen]
        CF[ConfigScreen]
        AN[AnalogScreen]
        HM[HomeScreen]
        LM[LabMembersScreen]
    end
    subgraph AI["AmadeusAI"]
        AMG[AmadeusManager]
        ACM[AIChatManager]
        CORE[AICore]
        TOOLS[AITools]
        CFG[AIConfigEditor]
    end
    EV([MoodEvents])
    subgraph APPS["Apps"]
        MUX[MusicEx]
        SHX[SmartHomeEx]
    end
    subgraph SYS["System and HAL"]
        AUD[AudioDevice]
        MXP[MxPlayer]
        WIFI[WifiManager]
        DISP[DisplayDevice]
        TIME[TimeManager]
        VK[VoiceKey]
    end

    AM --> AMG
    AM -.-> EV
    SHX -.-> EV
    AM -.-> TOOLS
    AC --> ACM
    AC --> CORE
    AMG --> CORE
    ACM --> CORE
    MU --> MUX
    SH --> SHX
    AN --> MXP
    BO --> AUD
    VO --> AUD
    CF --> WIFI
    CF --> DISP
    CF --> CFG
    HM --> TIME
    LM --> VK
```

Dotted = no direct call: `AmadeusScreen` fires `MoodEvents::fireAngryExit()` when it is left while angry, and `SmartHomeEx` (registered in `setup()`) turns everything off; the tool list is also shared with `AITools`. `UIManager` itself also calls `AmadeusManager` to open and close the background voice-key session.

---

## ⚙️ Hardware Specifications & Constraints

Everything below is what the firmware actually uses (pins taken from the source). The device currently runs from USB power; there is **no battery** yet.

| Component | Hardware / Parameter | Notes |
| :--- | :--- | :--- |
| **Main Controller** | ESP32-2432S028 (CYD), `esp32dev` | Dual-core Tensilica LX6, **no PSRAM**; `-Os`, `huge_app.csv` partition, LVGL pool is only 32 KB |
| **Display** | 2.8" ILI9341, 240×320 (HSPI) | TFT_eSPI; MISO 12, MOSI 13, SCLK 14, CS 15, DC 2; backlight GPIO 21 (PWM) |
| **Touch** | XPT2046 resistive | Bit-banged (`XPT2046Soft`): CLK 25, MISO 39, MOSI 32, CS 33, IRQ 36, so the hardware VSPI stays free for the SD card |
| **Light sensor** | Onboard LDR, GPIO 34 (ADC1) | Auto-dims the backlight (log scale, floor 25%) via an `esp_timer` |
| **Microphone** | INMP441 I2S MEMS mic | BCLK 22, WS 27, DIN 35; 16 kHz uplink to Gemini Live |
| **Speaker** | Onboard 2-pin speaker connector via SC8002B amp | DAC channel 2 on GPIO 26 (8-bit analog, 24 kHz); GPIO 25 is the touch clock, so the other DAC channel is never enabled |
| **Storage** | microSD slot (VSPI) | SCK 18, MISO 19, MOSI 23, CS 5; MP3 library for `MusicEx` and `/ai_config.json` |
| **Network** | WiFi 2.4 GHz | Gemini Live (WSS), Adafruit IO MQTT, LG TV over DIAL/SSDP/Wake-on-LAN, YouTube Data API |
| **Remote node** | ESP8266 over MQTT | Controls 4× relays (active-LOW) and 4× decor LEDs |
| **Power** | USB 5 V | No battery or fuel gauge; the status bar battery icon stays hidden until a reading exists |

--- | :--- | :--- |
| **Main Controller** | ESP32-2432S028 (CYD) | Dual-core Tensilica LX6, 240x320 Capacitive/Resistive Touch |
| **Memory** | NO PSRAM (~80.1% Flash budget) | Optimized via `-Os`, `huge_app.csv`, zero-heap dynamic allocations |
| **Battery Monitor** | GPIO 34 + 3x 10kΩ Divider | Real-time voltage sensing for 18650 Li-ion cell |
| **Display Backlight** | GPIO 21 (PWM) | Dimmable backlight for dark mode / schedule protocols |
| **Telemetry Node** | ESP8266 (Remote Node) | Controls 4x Relays (Active-LOW) & 4x Decor LEDs |
| **Audio (Upcoming)** | INMP441 I2S Microphone | Mic input channel prepared for raw AI audio stream |

---

## 📡 MQTT Communication Architecture

### 1. Command Channel (`dzes/feeds/MyHome`)
Commands sent from CYD to remote ESP8266 nodes:
* `w0` – `w3` : Toggle Relay 0 through 3
* `K` : Toggle Manual LED FX Engine
* `Led` : Toggle all decor LEDs
* `Ard` : Request force sync from node

### 2. Telemetry Channel (`dzes/feeds/YourHome`)
Payload received by CYD for UI state synchronization:
```json
{
  "r": [0, 1, 0, 1],
  "fx": 0
}
```
* `r`: Array of 4 relay output states (`1` = ON, `0` = OFF)
* `fx`: Manual FX engine state (`1` = Active, `0` = Inactive)

---

## 🎭 Character Mood System (`Amadeus Core`)

```
                 [ User Voice / Touch Input ]
                              │
                              ▼
                      [ AI Mood Engine ]
                              │
            ┌─────────────────┴─────────────────┐
            ▼                                   ▼
     [ Normal / Calm ]                   [ Mood = Angry ]
            │                                   │
   Standard Dialog & UI             1. Read Current Relay States
   Controls Unlocked                2. Send Toggle 'wX' for Active Relays
                                    3. Send 'K' to Stop FX Engine
                                    4. CYD Display Glitch (0.3s)
                                    5. Switch UI to "CONNECTING..." (Camera Off)
```

---

## 🛠 Project Structure

```
FG11_Amadeus_OS/
├── include/                      # lv_conf.h, UserConfig.local.h (per-machine overrides, git-ignored)
├── scripts/
│   ├── patchify_amadeus_frames.py # Full frames → base + eye/mouth patches
│   ├── make_boot_anim.py          # assets/startup.gif → src/UI/BootAnim.{h,cpp}
│   ├── transparent_amadeus_base.py # Amadeus base: background -> transparent palette entry (GrabCut)
│   └── indexify_images.py         # RGB565 → LVGL indexed 8/4/2/1-bit (--amadeus lossless, --wall lossy)
├── sim/                          # Native (PC) simulator & Windows widget
├── src/
│   ├── UI/
│   │   ├── Shell/
│   │   │   ├── BaseScreen.h      # Abstract screen: status bar + custom gestures only
│   │   │   └── UIManager.cpp     # Transitions + UI_SCREEN_POLICY (idle→Analog, background, voice key)
│   │   ├── Widgets/              # UiWidget family: Radar, Visualizer, TerminalWidget
│   │   └── Screens/
│   │       └── AmadeusScreen.cpp # Main Kurisu avatar & hub screen
│   ├── Apps/                     # Feature modules (Ex suffix): MusicEx, SmartHomeEx, TvCtrlerEx, YouTubeEx, WibuGachaEx
│   ├── System/                   # Platform services: WifiManager, SDManager, TimeManager, TaskManager, MxPlayer
│   ├── AmadeusAI/                # Gemini Live: AICore (WSS), AITools, AIConfig, AmadeusManager
│   ├── HAL/                      # AudioDevice (mic + DAC speaker), DisplayDevice (TFT, touch, LDR), XPT2046Soft
│   ├── Platform/                 # Platform layer (ESP32 / native simulator)
│   ├── data/                     # Static data: WibuLaws (generated cards + config macros), SteinsGate/ (lore, lab members, quiz math)
│   └── main.cpp                  # Entry point & non-blocking task loop
├── platformio.ini                # Build flags (-Os) & partition table
└── README.md                     # Project documentation
```

---

## 🧪 Future Roadmap

**Wibu gacha**
- [ ] Card exchange (Swap button is a placeholder).

**Known issues to fix**
- [ ] Gemini Live session resumption + `GoAway` handling (the connection drops after ≈ 10 min) with context window compression.
- [ ] Speaker hiss: the 8-bit DAC path is noisy at low volume.

**Hardware ideas**
- [ ] Battery power: 18650 + charge/protection board. No free ADC1 pin is left (32/33 touch, 34 LDR, 35 mic, 36/39 touch), so use an I2C fuel gauge (e.g. MAX17048); `StatusBar` already shows the icon once `statusBarBatteryPercent()` returns a value.
- [ ] I2S amplifier output (MAX98357A) to replace the 8-bit DAC and remove the hiss.
- [ ] IR emitter for what DIAL cannot do on the TV (volume, power-off, key presses).

**Software ideas**
- [ ] Real mouth artwork for lip-sync and more moods using the base + patch format.
- [ ] Convert the wallpaper to indexed color (`scripts/indexify_images.py --wall`, −72 KB flash).
- [ ] OTA firmware update over WiFi.
- [ ] Optional LAN relay server (plain WebSocket, no TLS on the device) to free heap during Gemini sessions.
- [ ] Remember the last played track and volume across reboots (NVS).

---

*El Psy Kongroo.*
