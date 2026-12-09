#include "MxPlayer.h"
#include "TaskConfig.h"
#include "AudioDevice.h"
#include "SDManager.h"
#include "DisplayDevice.h"
#include <math.h>
#include <TJpg_Decoder.h>       // PlatformIO: lib_deps = bodmer/TJpg_Decoder
#include <lvgl.h>
#include <FS.h>

using fs::File;   // arduino-esp32 3.x: File nằm trong namespace fs
#include "esp_timer.h"

// minimp3: header-only. Tải minimp3.h (https://raw.githubusercontent.com/lieff/minimp3/master/minimp3.h) bỏ vào src/ cùng MxPlayer.cpp. KHÔNG dùng lib_deps (repo có thư mục player/ dùng SDL, PlatformIO sẽ cố biên dịch và lỗi)
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"

#define MX_EXTRA_AUDIO     (16 * 1024)   // ngoài stack: mp3dec_t ~7 KB + đệm đọc 4 KB + đệm PCM 2,3 KB + dư
#define MX_STACK_MP3       (18 * 1024)   // minimp3 (không SIMD) dùng ~11 KB stack cho bảng tạm; 20 KB là dư an toàn
#define MX_STACK_OTHER     (8 * 1024)    // wav / avi
#define MX_IN_BUF          4096          // đệm đọc MP3 (>= 2 frame tối đa 1441 B)

#define MXV_FRAME_BUF      (32 * 1024)   // đệm 1 khung JPEG; khung lớn hơn bị bỏ qua
#define MXV_AUDIO_BUF      4096
#define MXV_SCR_W          320
#define MXV_SCR_H          240

static volatile bool g_active = false;        // đang vẽ video thẳng lên TFT: chặn LVGL flush
static volatile bool g_needRedraw = false;

// Đệm MP3 cấp TRƯỚC khi tạo task (lúc heap còn khối lớn), task chỉ dùng và giải phóng
static mp3dec_t *g_mp3dec = nullptr;
static uint8_t  *g_mp3in  = nullptr;
static int16_t  *g_mp3pcm = nullptr;
static void mp3BufFree() {
    free(g_mp3dec); free(g_mp3in); free(g_mp3pcm);
    g_mp3dec = nullptr; g_mp3in = nullptr; g_mp3pcm = nullptr;
}
static bool mp3BufAlloc() {
    mp3BufFree();
    g_mp3dec = (mp3dec_t *)malloc(sizeof(mp3dec_t));
    g_mp3in  = (uint8_t *)malloc(MX_IN_BUF);
    g_mp3pcm = (int16_t *)malloc(MINIMP3_MAX_SAMPLES_PER_FRAME * sizeof(int16_t));
    if (g_mp3dec && g_mp3in && g_mp3pcm) return true;
    Serial.printf("[MP3 OOM] dec=%p in=%p pcm=%p max=%u free=%u\n", g_mp3dec, g_mp3in, g_mp3pcm,
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
    mp3BufFree();
    return false;
}

bool MxPlayer::blocksFlush() { return g_active; }

void MxPlayer::uiPoll() {
    if (g_needRedraw) {
        g_needRedraw = false;
        lv_obj_invalidate(lv_scr_act());
    }
}

MxPlayer &MxPlayer::getInstance() {
    static MxPlayer inst;
    return inst;
}

// ---- Đọc SD có khóa bus dùng chung (AIConfig / task khác cũng có thể đụng SD) ----
static size_t sdRead(File &f, uint8_t *dst, size_t n) {
    SemaphoreHandle_t m = SDManager::getInstance().mutex();
    if (m && xSemaphoreTakeRecursive(m, pdMS_TO_TICKS(2000)) != pdTRUE) return 0;
    size_t r = f.read(dst, n);
    if (m) xSemaphoreGiveRecursive(m);
    return r;
}

static bool sdSeek(File &f, uint32_t pos) {
    SemaphoreHandle_t m = SDManager::getInstance().mutex();
    if (m && xSemaphoreTakeRecursive(m, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    bool ok = f.seek(pos);
    if (m) xSemaphoreGiveRecursive(m);
    return ok;
}

static inline uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline uint16_t le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

// ---- Visualizer: phổ 16 dải (Goertzel trên 256 mẫu đầu của mỗi khối), thang dB 0..255 ----
static volatile uint8_t g_bands[MxPlayer::BANDS];

static void pushVisual(const int16_t *pcm, size_t frames, int ch, uint32_t rate) {
    const int N = 256;
    if (frames < 64 || rate < 8000) return;
    int n = frames < (size_t)N ? (int)frames : N;
    float x[N];
    for (int i = 0; i < n; i++) {                                   // trộn mono + cửa sổ Hann nhẹ
        float s = (ch == 2) ? 0.5f * ((float)pcm[2 * i] + (float)pcm[2 * i + 1]) : (float)pcm[i];
        float w = 0.5f - 0.5f * cosf(6.2831853f * i / (n - 1));
        x[i] = s * w * (1.0f / 32768.0f);
    }
    const float fLo = 60.0f, fHi = fminf(9000.0f, rate * 0.45f);
    const float ratio = powf(fHi / fLo, 1.0f / (MxPlayer::BANDS - 1));
    float f = fLo;
    for (int b = 0; b < MxPlayer::BANDS; b++, f *= ratio) {
        float coeff = 2.0f * cosf(6.2831853f * f / rate);
        float s1 = 0, s2 = 0;
        for (int i = 0; i < n; i++) {
            float s0 = x[i] + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        float p = s1 * s1 + s2 * s2 - coeff * s1 * s2;
        float amp = sqrtf(p > 0 ? p : 0) * (4.0f / n);              // ~biên độ (Hann: bù 2x, Goertzel: 2/N)
        float db = 20.0f * log10f(amp + 1e-6f);                      // 0 dB = full scale
        float v = (db + 54.0f) / 48.0f;                               // -54 dB -> 0, -6 dB -> 1
        if (v < 0) v = 0;
        if (v > 1) v = 1;
        g_bands[b] = (uint8_t)(v * 255.0f);
    }
}

static void clearVisual() { for (int b = 0; b < MxPlayer::BANDS; b++) g_bands[b] = 0; }

void MxPlayer::getBands(uint8_t *out) const {
    for (int b = 0; b < BANDS; b++) out[b] = (playing && !paused) ? g_bands[b] : 0;
}

// Giữ nguyên chỗ khi tạm dừng; trả về số µs đã chờ (để video dời mốc thời gian)
uint64_t MxPlayer::holdWhilePaused() {
    if (!paused) return 0;
    uint64_t t0 = esp_timer_get_time();
    while (paused && !stopReq) vTaskDelay(pdMS_TO_TICKS(20));
    return (uint64_t)(esp_timer_get_time() - t0);
}

void MxPlayer::pause()  { if (playing) { paused = true; clearVisual(); } }
void MxPlayer::resume() { paused = false; }

// ---- TJpg_Decoder -> TFT ----
static bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bmp) {
    if (y >= MXV_SCR_H) return false;
    DisplayDevice::getInstance().getTFT().pushImage(x, y, w, h, bmp);
    return true;
}

static bool endsWith(const char *s, const char *ext) {
    size_t n = strlen(s), e = strlen(ext);
    return n > e && strcasecmp(s + n - e, ext) == 0;
}

// ---------------------------------------------------------------------------------------------
// Điểm vào chung: một task, một trạng thái; âm thanh và video chung loa nên không chạy song song.
// ---------------------------------------------------------------------------------------------
bool MxPlayer::start(Mode m, const char *path, bool blocking) {
    if (!path || !*path) return false;
    if (playing) stop();
    errMsg[0] = 0;

    uint32_t stack = MX_STACK_OTHER;
    if (m == MODE_AUDIO) {
        if (!endsWith(path, ".wav") && !endsWith(path, ".mp3")) {
            setErr("Only .wav/.mp3 supported");
            return false;
        }
        if (endsWith(path, ".mp3")) stack = MX_STACK_MP3;
    } else if (!endsWith(path, ".avi")) {
        setErr("Only .avi (MJPEG) supported");
        return false;
    }

    // Stack của task là MỘT khối liền; các đệm còn lại cấp phát nhỏ lẻ trong task => chỉ cần khối lớn nhất >= stack + dư
    // và tổng heap trống >= stack + đệm. (Trước đây đòi khối liền 48 KB nên heap phân mảnh là từ chối ngay.)
    size_t big = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    size_t freeAll = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    size_t needBig  = (m == MODE_AUDIO) ? stack + 128 : (MXV_FRAME_BUF + 12 * 1024);
    size_t needFree = (m == MODE_AUDIO) ? stack + MX_EXTRA_AUDIO : (MXV_FRAME_BUF + 16 * 1024);
    if (big < needBig || freeAll < needFree) {
        Serial.printf("[MxPlayer] Không đủ heap: khối lớn nhất %u B (cần %u), tổng trống %u B (cần %u)\n",
                      (unsigned)big, (unsigned)needBig, (unsigned)freeAll, (unsigned)needFree);
        setErr("Not enough memory");
        return false;
    }
    if (!SDManager::getInstance().ensureMounted()) {
        setErr("No SD card");
        return false;
    }

    const bool isMp3 = (m == MODE_AUDIO) && endsWith(path, ".mp3");
    if (isMp3 && !mp3BufAlloc()) {
        setErr("MP3: out of memory");
        return false;
    }

    strlcpy(curPath, path, sizeof(curPath));
    mode = m;
    stopReq = false;
    paused = false;
    clearVisual();
    pct = 0;
    playing = true;
    if (xTaskCreatePinnedToCore(taskEntry, "MxPlayer", stack, this, TASK_MXPLAYER_PRIO, &task, TASK_MXPLAYER_CORE) != pdPASS) {
        playing = false;
        task = NULL;
        if (isMp3) mp3BufFree();
        setErr("Cannot create task (memory)");
        return false;
    }
    if (blocking) while (playing) vTaskDelay(pdMS_TO_TICKS(20));
    return true;
}

bool MxPlayer::playAudio(const char *path, bool blocking) { return start(MODE_AUDIO, path, blocking); }
bool MxPlayer::playVideo(const char *path, bool blocking) { return start(MODE_VIDEO, path, blocking); }

void MxPlayer::stop() {
    if (!playing) return;
    stopReq = true;
    AudioDevice::getInstance().flushSpeaker();
    uint32_t t0 = millis();
    while (playing && millis() - t0 < 3000) vTaskDelay(pdMS_TO_TICKS(10));
}

void MxPlayer::taskEntry(void *arg) {
    static_cast<MxPlayer *>(arg)->run();
    vTaskDelete(NULL);
}

void MxPlayer::run() {
    TFT_eSPI &tft = DisplayDevice::getInstance().getTFT();
    bool oldSwap = false;
    const bool video = (mode == MODE_VIDEO);

    if (video) {
        oldSwap = tft.getSwapBytes();
        g_active = true;                                // chặn LVGL flush
        vTaskDelay(pdMS_TO_TICKS(80));                  // chờ lần flush đang dở (nếu có) xong
        tft.fillScreen(TFT_BLACK);
        tft.setSwapBytes(true);                         // TJpgDec xuất RGB565 little-endian
        TJpgDec.setJpgScale(1);
        TJpgDec.setSwapBytes(false);
        TJpgDec.setCallback(tftOutput);
        nShown = nDropped = 0;
    }

    bool completed = false;
    do {
        File f;
        {
            SemaphoreHandle_t m = SDManager::getInstance().mutex();
            if (m) xSemaphoreTakeRecursive(m, pdMS_TO_TICKS(2000));
            f = SDManager::getInstance().fs().open(curPath);
            if (m) xSemaphoreGiveRecursive(m);
        }
        if (!f) {
            setErr("Cannot open file");
            completed = false;
            break;
        }
        AudioDevice::getInstance().resetResampler();
        if (video)                       completed = playAvi(f);
        else if (endsWith(curPath, ".mp3")) completed = playMp3(f);
        else                             completed = playWav(f);
        f.close();
    } while (loop && completed && !stopReq);

    if (!completed && !stopReq && !errMsg[0]) setErr("Playback error (bad/unsupported file)");
    if (completed && !stopReq) {
        pct = 100;
        AudioDevice::getInstance().drainSpeaker(video ? 1000 : 1500);
    }
    if (video) {
        tft.setSwapBytes(oldSwap);
        Serial.printf("[MxPlayer] Video kết thúc (%s) hiện=%u bỏ=%u\n", completed ? "xong" : "dừng/lỗi",
                      (unsigned)nShown, (unsigned)nDropped);
        g_needRedraw = true;                            // UI task sẽ vẽ lại LVGL
        g_active = false;
    } else {
        Serial.printf("[MxPlayer] Âm thanh kết thúc (%s)\n", completed ? "xong" : "dừng/lỗi");
    }

    clearVisual();
    DoneCb cb = onDone;
    bool ok = completed && !stopReq;
    task = NULL;
    playing = false;
    if (cb) cb(ok);
}

// ---------------------------------------------------------------------------------------------
// WAV: duyệt chunk đến 'data' (bỏ qua LIST/fact nếu có), chỉ nhận PCM 16-bit.
// ---------------------------------------------------------------------------------------------
bool MxPlayer::playWav(File &f) {
    uint8_t hdr[12];
    if (sdRead(f, hdr, 12) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        setErr("Not a valid WAV file");
        return false;
    }
    int ch = 2, bits = 16;
    uint32_t rate = 16000, dataLeft = 0;
    bool haveFmt = false;
    for (;;) {
        uint8_t ck[8];
        if (sdRead(f, ck, 8) != 8) return false;
        uint32_t sz = ck[4] | (ck[5] << 8) | (ck[6] << 16) | ((uint32_t)ck[7] << 24);
        if (!memcmp(ck, "fmt ", 4)) {
            uint8_t fmt[16];
            if (sz < 16 || sdRead(f, fmt, 16) != 16) return false;
            ch   = fmt[2] | (fmt[3] << 8);
            rate = fmt[4] | (fmt[5] << 8) | (fmt[6] << 16) | ((uint32_t)fmt[7] << 24);
            bits = fmt[14] | (fmt[15] << 8);
            haveFmt = true;
            if (sz > 16) f.seek(f.position() + sz - 16 + (sz & 1));
        } else if (!memcmp(ck, "data", 4)) {
            dataLeft = sz;
            break;
        } else {
            f.seek(f.position() + sz + (sz & 1));
        }
    }
    if (!haveFmt || bits != 16 || (ch != 1 && ch != 2) || rate < 8000 || rate > 48000) {
        setErr("WAV must be 16-bit PCM");
        return false;
    }
    Serial.printf("[MxPlayer] WAV %d ch, %u Hz\n", ch, (unsigned)rate);

    uint32_t avail = f.size() - f.position();
    uint32_t total = (dataLeft && dataLeft < avail) ? dataLeft : avail;   // size=0/0xFFFFFFFF khi ghi stream
    if (total == 0) return false;
    uint32_t done = 0;
    uint8_t buf[1024];
    const size_t frameBytes = 2 * (size_t)ch;
    while (!stopReq && done < total) {
        holdWhilePaused();
        size_t want = sizeof(buf);
        if (want > total - done) want = total - done;
        size_t r = sdRead(f, buf, want);
        if (r < frameBytes) break;
        size_t frames = r / frameBytes;
        const int16_t *s = (const int16_t *)buf;
        pushVisual(s, frames, ch, rate);
        if (!AudioDevice::getInstance().writePcm16(s, frames, ch, rate)) { setErr("Speaker not ready"); return false; }
        done += r;
        pct = (int)((uint64_t)done * 100 / total);
    }
    return !stopReq;
}

// ---------------------------------------------------------------------------------------------
// MP3: minimp3 kiểu streaming: đệm 4 KB, giải mã từng frame, dồn phần dư lên đầu rồi đọc thêm.
// ---------------------------------------------------------------------------------------------
bool MxPlayer::playMp3(File &f) {
    mp3dec_t *dec = g_mp3dec;
    uint8_t *in = g_mp3in;
    int16_t *pcm = g_mp3pcm;
    if (!dec || !in || !pcm) {
        setErr("MP3: out of memory");
        return false;
    }
    mp3dec_init(dec);

    const uint32_t fsize = f.size();
    uint8_t id3[10];                                             // bỏ thẻ ID3v2 ở đầu file
    if (sdRead(f, id3, 10) == 10 && !memcmp(id3, "ID3", 3)) {
        uint32_t tag = ((id3[6] & 0x7F) << 21) | ((id3[7] & 0x7F) << 14) | ((id3[8] & 0x7F) << 7) | (id3[9] & 0x7F);
        f.seek(10 + tag);
    } else {
        f.seek(0);
    }

    size_t have = 0;
    bool eof = false, announced = false, ok = true;
    int badRun = 0;

    while (!stopReq) {
        holdWhilePaused();
        if (!eof && have < MX_IN_BUF) {
            size_t r = sdRead(f, in + have, MX_IN_BUF - have);
            if (r == 0) eof = true; else have += r;
        }
        if (have == 0) break;

        mp3dec_frame_info_t info;
        int samples = mp3dec_decode_frame(dec, in, (int)have, pcm, &info);

        if (info.frame_bytes == 0) {                             // chưa đủ dữ liệu cho 1 frame
            if (eof) break;
            if (have == MX_IN_BUF) have = 0;                     // đệm đầy mà không thấy frame: bỏ rác
            continue;
        }
        if (samples > 0) {
            if (!announced) {
                Serial.printf("[MxPlayer] MP3 %d ch, %d Hz, %d kbps\n", info.channels, info.hz, info.bitrate_kbps);
                announced = true;
            }
            badRun = 0;
            if (info.channels < 1 || info.channels > 2 || info.hz < 8000 || info.hz > 48000) { ok = false; break; }
            pushVisual(pcm, (size_t)samples, info.channels, (uint32_t)info.hz);
            if (!AudioDevice::getInstance().writePcm16(pcm, (size_t)samples, info.channels, (uint32_t)info.hz)) {
                setErr("Speaker not ready");
                ok = false;
                break;
            }
        } else if (++badRun > 200) {                             // quá nhiều frame hỏng liên tiếp
            ok = false;
            break;
        }
        have -= info.frame_bytes;
        memmove(in, in + info.frame_bytes, have);
        pct = fsize ? (int)((uint64_t)f.position() * 100 / fsize) : 0;
    }
    Serial.printf("[MxPlayer] StackHWM=%u\n", (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)));
    mp3BufFree();
    return ok && !stopReq;
}

// ---------------------------------------------------------------------------------------------
// Đọc 1 file AVI: đọc header (hdrl) -> tìm danh sách 'movi' -> phát tuần tự từng chunk.
// ---------------------------------------------------------------------------------------------
bool MxPlayer::playAvi(File &f) {
    uint8_t h[12];
    if (sdRead(f, h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "AVI ", 4)) {
        Serial.println("[MxPlayer] Không phải file AVI");
        return false;
    }

    uint32_t usPerFrame = 83333;                         // 12 fps nếu header thiếu
    int vIdx = -1, aIdx = -1, curStream = -1;
    bool vMjpg = false, vHasScale = false;
    uint32_t vW = 0, vH = 0, vScale = 0, vRate = 0;
    int aCh = 1, aBits = 16, aTag = 0;
    uint32_t aRate = 24000;
    uint8_t curType = 0;                                 // 'v' hoặc 'a' của strh gần nhất
    uint32_t moviEnd = 0;
    bool foundMovi = false;

    // Duyệt phẳng: 'LIST hdrl' / 'LIST strl' được "đi vào" (đọc tiếp nội dung), LIST khác (odml, INFO) thì bỏ qua.
    while (!foundMovi) {
        uint8_t ck[8];
        if (sdRead(f, ck, 8) != 8) { Serial.println("[MxPlayer] Hết file khi đọc header"); return false; }
        uint32_t sz = le32(ck + 4);
        uint32_t pad = sz & 1;
        if (!memcmp(ck, "LIST", 4)) {
            uint8_t t[4];
            if (sdRead(f, t, 4) != 4) return false;
            if (!memcmp(t, "movi", 4)) { moviEnd = f.position() + sz - 4; foundMovi = true; break; }
            if (!memcmp(t, "hdrl", 4)) continue;
            if (!memcmp(t, "strl", 4)) { curStream++; continue; }
            sdSeek(f, f.position() + sz - 4 + pad);
        } else if (!memcmp(ck, "avih", 4)) {
            uint8_t b[56];
            uint32_t n = sz < sizeof(b) ? sz : sizeof(b);
            if (sdRead(f, b, n) != n) return false;
            usPerFrame = le32(b);
            if (sz > n) sdSeek(f, f.position() + sz - n + pad);
        } else if (!memcmp(ck, "strh", 4)) {
            uint8_t b[56];
            uint32_t n = sz < sizeof(b) ? sz : sizeof(b);
            if (sdRead(f, b, n) != n) return false;
            if (!memcmp(b, "vids", 4)) {
                curType = 'v';
                vIdx = curStream;
                vMjpg = !memcmp(b + 4, "MJPG", 4) || !memcmp(b + 4, "mjpg", 4);
                vScale = le32(b + 20); vRate = le32(b + 24);
                vHasScale = vScale && vRate;
            } else if (!memcmp(b, "auds", 4)) {
                curType = 'a';
                aIdx = curStream;
            } else curType = 0;
            if (sz > n) sdSeek(f, f.position() + sz - n + pad);
        } else if (!memcmp(ck, "strf", 4)) {
            uint8_t b[40];
            uint32_t n = sz < sizeof(b) ? sz : sizeof(b);
            if (sdRead(f, b, n) != n) return false;
            if (curType == 'v' && n >= 20) {
                vW = le32(b + 4);
                vH = le32(b + 8);
                if (!memcmp(b + 16, "MJPG", 4) || !memcmp(b + 16, "mjpg", 4)) vMjpg = true;
            } else if (curType == 'a' && n >= 16) {
                aTag = le16(b);
                aCh = le16(b + 2);
                aRate = le32(b + 4);
                aBits = le16(b + 14);
            }
            if (sz > n) sdSeek(f, f.position() + sz - n + pad);
        } else {
            sdSeek(f, f.position() + sz + pad);          // JUNK, vprp, strn, ...
        }
    }

    if (vIdx < 0 || !vMjpg) { Serial.println("[MxPlayer] Video không phải MJPEG (dùng -c:v mjpeg)"); return false; }
    if (vHasScale) usPerFrame = (uint32_t)((uint64_t)vScale * 1000000ULL / vRate);
    if (usPerFrame < 20000) usPerFrame = 20000;          // tối đa 50 fps cho khỏi chia nhỏ
    bool hasAudio = aIdx >= 0 && aTag == 1 && aBits == 16 && (aCh == 1 || aCh == 2) && aRate >= 8000 && aRate <= 48000;
    if (aIdx >= 0 && !hasAudio)
        Serial.printf("[MxPlayer] Bỏ qua âm thanh (tag=%d bits=%d ch=%d): cần PCM 16-bit\n", aTag, aBits, aCh);
    Serial.printf("[MxPlayer] %ux%u, %.1f fps, tiếng: %s (%d ch, %u Hz)\n", (unsigned)vW, (unsigned)vH,
                  1000000.0f / usPerFrame, hasAudio ? "có" : "không", aCh, (unsigned)aRate);

    // Giảm tỉ lệ nếu video lớn hơn màn hình
    uint8_t scale = 1;
    while ((vW / scale > MXV_SCR_W || vH / scale > MXV_SCR_H) && scale < 8) scale *= 2;
    TJpgDec.setJpgScale(scale);
    int16_t dw = vW / scale, dh = vH / scale;
    int16_t ox = dw < MXV_SCR_W ? (MXV_SCR_W - dw) / 2 : 0;
    int16_t oy = dh < MXV_SCR_H ? (MXV_SCR_H - dh) / 2 : 0;

    uint8_t *vbuf = (uint8_t *)malloc(MXV_FRAME_BUF);
    uint8_t *abuf = (uint8_t *)malloc(MXV_AUDIO_BUF);
    if (!vbuf || !abuf) { free(vbuf); free(abuf); Serial.println("[MxPlayer] Hết heap"); return false; }

    AudioDevice::getInstance().resetResampler();
    nShown = nDropped = 0;
    TFT_eSPI &tft = DisplayDevice::getInstance().getTFT();
    tft.fillScreen(TFT_BLACK);

    char vId[5], aId[5];
    snprintf(vId, sizeof(vId), "%02ddc", vIdx);
    snprintf(aId, sizeof(aId), "%02dwb", aIdx);

    uint64_t t0 = 0;                                     // mốc thời gian thật của khung 0
    uint32_t vFrameNo = 0;
    bool ok = true;

    while (!stopReq) {
        { uint64_t pu = holdWhilePaused(); if (pu && t0) t0 += pu; }
        uint32_t pos = f.position();
        if (pos + 8 > moviEnd) break;
        uint8_t ck[8];
        if (sdRead(f, ck, 8) != 8) break;
        uint32_t sz = le32(ck + 4);
        uint32_t pad = sz & 1;

        if (!memcmp(ck, "LIST", 4)) {                    // 'LIST rec ': đi vào trong
            sdSeek(f, f.position() + 4);
            continue;
        }

        if (!memcmp(ck, vId, 4)) {
            if (t0 == 0) t0 = esp_timer_get_time();
            uint64_t due = t0 + (uint64_t)vFrameNo * usPerFrame;
            vFrameNo++;
            uint64_t now = esp_timer_get_time();

            bool tooBig = sz > MXV_FRAME_BUF;
            bool late = now > due + usPerFrame;          // trễ hơn 1 nhịp: bỏ khung này
            if (tooBig || late || sz == 0) {
                sdSeek(f, f.position() + sz + pad);
                nDropped++;
                continue;
            }
            if (sdRead(f, vbuf, sz) != sz) break;
            if (pad) sdSeek(f, f.position() + 1);

            if (now < due) {                             // sớm: đợi đến giờ
                uint32_t wait = (uint32_t)((due - now) / 1000);
                if (wait) vTaskDelay(pdMS_TO_TICKS(wait));
            }
            tft.startWrite();
            JRESULT r = TJpgDec.drawJpg(ox, oy, vbuf, sz);
            tft.endWrite();
            if (r != JDR_OK) nDropped++; else nShown++;
        } else if (hasAudio && !memcmp(ck, aId, 4)) {
            uint32_t left = sz;
            const size_t frameBytes = 2 * (size_t)aCh;
            while (left && !stopReq) {
                size_t want = left < MXV_AUDIO_BUF ? left : MXV_AUDIO_BUF;
                want -= want % frameBytes;
                if (want == 0) { sdSeek(f, f.position() + left); left = 0; break; }
                if (sdRead(f, abuf, want) != want) { ok = false; break; }
                left -= want;
                if (t0 == 0) t0 = esp_timer_get_time();
                // Chặn khi ring đầy => giữ nhịp thời gian thực
                if (!AudioDevice::getInstance().writePcm16((const int16_t *)abuf, want / frameBytes, aCh, aRate)) {
                    ok = false;
                    break;
                }
            }
            if (!ok) break;
            if (left) sdSeek(f, f.position() + left);
            if (pad) sdSeek(f, f.position() + 1);
        } else {
            sdSeek(f, f.position() + sz + pad);          // idx1, chunk lạ...
        }
        taskYIELD();
    }

    free(vbuf);
    free(abuf);
    return ok && !stopReq;
}