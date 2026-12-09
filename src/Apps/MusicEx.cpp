#include "MusicEx.h"
#include "MxPlayer.h"
#include "SDManager.h"
#include <FS.h>

using fs::File;

// Cờ từ task phát sang UI task (callback chỉ đặt cờ)
static volatile bool g_trackEnded = false;
static void onTrackDone(bool completed) { if (completed) g_trackEnded = true; }

static bool isTrackFile(const char *name) {
    if (!name || name[0] == '.') return false;                 // bỏ file ẩn / "._xxx" của macOS
    size_t n = strlen(name);
    if (n < 5) return false;
    return strcasecmp(name + n - 4, ".mp3") == 0 || strcasecmp(name + n - 4, ".wav") == 0;
}

MusicEx &MusicEx::getInstance() {
    static MusicEx inst;
    return inst;
}

// ---------------------------------------------------------------------------------------------
// Quét SD
// ---------------------------------------------------------------------------------------------
void MusicEx::scanDir(const char *dirPath, int depth) {
    SDManager &sd = SDManager::getInstance();
    SemaphoreHandle_t m = sd.mutex();
    if (m) xSemaphoreTakeRecursive(m, pdMS_TO_TICKS(3000));
    File dir = sd.fs().open(dirPath);
    if (dir && dir.isDirectory()) {
        for (File e = dir.openNextFile(); e && trackCount < MUS_MAX_TRACKS; e = dir.openNextFile()) {
            const char *nm = e.name();
            if (e.isDirectory()) {
                // chỉ đi vào thư mục con 1 cấp, bỏ thư mục ẩn/hệ thống
                if (depth < 1 && nm && nm[0] != '.' && strcasecmp(nm, "System Volume Information") != 0) {
                    char sub[MUS_PATH_LEN];
                    snprintf(sub, sizeof(sub), "%s%s%s", dirPath, strcmp(dirPath, "/") ? "/" : "", nm);
                    e.close();
                    if (m) xSemaphoreGiveRecursive(m);
                    scanDir(sub, depth + 1);
                    if (m) xSemaphoreTakeRecursive(m, pdMS_TO_TICKS(3000));
                    continue;
                }
            } else if (isTrackFile(nm)) {
                char full[MUS_PATH_LEN];
                snprintf(full, sizeof(full), "%s%s%s", dirPath, strcmp(dirPath, "/") ? "/" : "", nm);
                if (strlen(full) < MUS_PATH_LEN - 1) {
                    strlcpy(paths[trackCount], full, MUS_PATH_LEN);
                    trackCount++;
                }
            }
            e.close();
        }
        dir.close();
    }
    if (m) xSemaphoreGiveRecursive(m);
}

uint16_t MusicEx::scan() {
    // Đang có phiên Gemini (TLS giữ vài chục KB heap) thì nhạc không đủ bộ nhớ: đóng phiên NGAY, trước khi gắn SD.
    // Rời Music thì AIChat/Amadeus tự nối lại khi mở (beginAudioStreamSession).
    // Nhạc đang chạy nền (hết giờ chuyển ANALOG_CLOCK mà không dừng): nhận lại phiên đang có, KHÔNG quét lại
    // (quét lại sẽ về bài 0 và quên trạng thái đang phát).
    if (paths && trackCount > 0 && MxPlayer::getInstance().isPlaying()) return trackCount;
    trackCount = 0;
    cur = 0;
    started = failed = false;
    if (!paths) paths = (char (*)[MUS_PATH_LEN])malloc((size_t)MUS_MAX_TRACKS * MUS_PATH_LEN);
    if (!paths) return 0;
    if (!SDManager::getInstance().ensureMounted()) return 0;
    scanDir("/", 1);          // gốc: không đi vào thư mục con
    scanDir("/music", 0);     // /music + 1 cấp thư mục con
    Serial.printf("[Music] Tim thay %u bai\n", trackCount);
    return trackCount;
}

void MusicEx::release() {
    MxPlayer::getInstance().setOnDone(nullptr);
    MxPlayer::getInstance().stop();
    g_trackEnded = false;
    SDManager::getInstance().unmountIfLazy();
    if (paths) { free(paths); paths = nullptr; }
    trackCount = 0;
    started = failed = false;
    memset(shown, 0, sizeof(shown));
}

// ---------------------------------------------------------------------------------------------
// Danh sách / tên
// ---------------------------------------------------------------------------------------------
const char *MusicEx::path(int idx) const {
    return (paths && idx >= 0 && idx < (int)trackCount) ? paths[idx] : "";
}

void MusicEx::setCurrent(int idx) {
    if (idx >= 0 && idx < (int)trackCount) cur = idx;
}

void MusicEx::displayName(int idx, char *out, size_t cap) const {
    if (!cap) return;
    const char *p = path(idx);
    const char *b = strrchr(p, '/');
    b = b ? b + 1 : p;
    size_t n = 0;
    for (; b[n] && n + 1 < cap; n++) out[n] = ((uint8_t)b[n] < 32 || (uint8_t)b[n] > 126) ? '?' : b[n];
    out[n] = 0;
    char *dot = strrchr(out, '.');
    if (dot) *dot = 0;
}

size_t MusicEx::listText(char *dst, size_t cap) const {
    if (!cap) return 0;
    dst[0] = 0;
    size_t used = 0;
    for (uint16_t i = 0; i < trackCount; i++) {
        char nm[40];
        displayName(i, nm, sizeof(nm));
        char line[48];
        int n = snprintf(line, sizeof(line), "%02u  %s%s", i + 1, nm, i + 1 < trackCount ? "\n" : "");
        if (n <= 0 || used + n + 1 >= cap) break;
        memcpy(dst + used, line, n + 1);
        used += n;
    }
    return used;
}

// ---------------------------------------------------------------------------------------------
// Điều khiển
// ---------------------------------------------------------------------------------------------
bool MusicEx::play(int idx) {
    if (trackCount == 0) return false;
    if (idx < 0) idx = trackCount - 1;
    if (idx >= (int)trackCount) idx = 0;
    cur = idx;
    g_trackEnded = false;
    MxPlayer &mx = MxPlayer::getInstance();
    mx.setOnDone(onTrackDone);
    mx.setLoop(false);
    started = mx.playAudio(paths[cur], false);
    failed = !started;
    return started;
}

void MusicEx::togglePlay() {
    MxPlayer &mx = MxPlayer::getInstance();
    if (mx.isPlaying()) mx.togglePause();
    else play(cur);
}

void MusicEx::next(bool fromEnd) {
    if (trackCount == 0) return;
    int n = cur + 1;
    if (fromEnd && rep == REP_ONE) n = cur;
    else if (rep == REP_SHUFFLE && trackCount > 1) {
        do { n = (int)(esp_random() % trackCount); } while (n == cur);
    }
    play(n);
}

void MusicEx::prev() {
    if (trackCount == 0) return;
    MxPlayer &mx = MxPlayer::getInstance();
    if (mx.isPlaying() && mx.progressPct() > 3) play(cur);
    else play(cur - 1);
}

MusicEx::Repeat MusicEx::cycleRepeat() {
    rep = (Repeat)((rep + 1) % 3);
    return rep;
}

const char *MusicEx::repeatLabel() const {
    return rep == REP_ALL ? "ALL" : rep == REP_ONE ? "ONE" : "SHUF";
}

// ---------------------------------------------------------------------------------------------
// Định kỳ
// ---------------------------------------------------------------------------------------------
bool MusicEx::update() {
    if (!g_trackEnded) return false;
    g_trackEnded = false;
    next(true);
    return true;
}

void MusicEx::levels(uint8_t out[MUS_BANDS]) {
    uint8_t raw[MUS_BANDS];
    MxPlayer::getInstance().getBands(raw);
    for (int i = 0; i < MUS_BANDS; i++) {
        if (raw[i] >= shown[i]) shown[i] = raw[i];
        else shown[i] = (shown[i] > 14) ? shown[i] - 14 : 0;
        out[i] = shown[i];
    }
}

uint8_t MusicEx::progress() const {
    MxPlayer &mx = MxPlayer::getInstance();
    return mx.isPlaying() ? (uint8_t)mx.progressPct() : 0;
}

MusicEx::State MusicEx::state() const {
    if (trackCount == 0) return ST_NO_MUSIC;
    MxPlayer &mx = MxPlayer::getInstance();
    if (mx.isPlaying()) return mx.isPaused() ? ST_PAUSED : ST_PLAYING;
    if (failed || mx.lastError()[0]) return ST_ERROR;
    return started ? ST_STOPPED : ST_READY;
}

const char *MusicEx::errorText() const {
    const char *e = MxPlayer::getInstance().lastError();
    return (e && e[0]) ? e : (failed ? "Cannot play" : "");
}