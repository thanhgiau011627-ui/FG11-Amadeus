#pragma once
#include "FgPlatform.h"
#include <FS.h>

// MxPlayer - phát âm thanh và video từ thẻ SD (một module, một task, chung loa DAC của AudioDevice).
//
// ÂM THANH  playAudio(path)
//   - .wav : PCM 16-bit mono/stereo, 8-48 kHz
//   - .mp3 : MPEG-1/2/2.5 Layer III (minimp3), CBR/VBR, mono/stereo, 8-48 kHz
//   Loa DAC là 8-bit mono 24 kHz: mọi thứ được trộn mono và nội suy về 24 kHz (AudioDevice::writePcm16).
//
// VIDEO  playVideo(path)
//   - .avi, video MJPEG, âm thanh PCM 16-bit (tùy chọn). Vẽ THẲNG lên TFT (TJpg_Decoder), LVGL bị chặn flush.
//   Chuyển bằng ffmpeg (12 fps, 320x240, tiếng 24 kHz mono, ~180 KB/s):
//     ffmpeg -i tap1.mkv -vf "fps=12,scale=320:240:force_original_aspect_ratio=decrease,pad=320:240:(ow-iw)/2:(oh-ih)/2"
//            -c:v mjpeg -q:v 9 -pix_fmt yuvj420p -c:a pcm_s16le -ar 24000 -ac 1 -f avi tap1.avi
//   Tiếng làm "đồng hồ": ghi vào ring buffer loa bị chặn khi đầy nên tự giãn nhịp; khung trễ quá 1 nhịp bị bỏ.
//
// Cách dùng:
//   MxPlayer::getInstance().playAudio("/music/a.mp3");          // chạy nền, trả về ngay
//   MxPlayer::getInstance().playVideo("/anime/op.avi", true);   // chặn đến khi xong
//   MxPlayer::getInstance().stop();
//
// Chỉ một thứ phát tại một thời điểm: gọi playAudio/playVideo khi đang phát sẽ dừng cái cũ trước.
// Móc nối UI: DisplayDevice::disp_flush_cb hỏi blocksFlush(); UIManager::tick() gọi uiPoll().
// Bộ nhớ: MP3 ~35-48 KB (stack 24 KB); video stack 8 KB + đệm khung 32 KB. Phiên Gemini Live (TLS)
// cần ~86 KB trống nên đừng phát khi đang gọi AI; start() từ chối nếu block heap lớn nhất quá nhỏ.
class MxPlayer {
public:
    typedef void (*DoneCb)(bool completed);   // completed=false nếu bị stop() hoặc lỗi

    static MxPlayer &getInstance();

    bool playAudio(const char *path, bool blocking = false);
    bool playVideo(const char *path, bool blocking = false);
    void stop();                               // dừng ngay, chờ task thoát
    void pause();                              // tạm dừng (giữ vị trí); resume() để chạy tiếp
    void resume();
    void togglePause() { if (paused) resume(); else pause(); }
    bool isPaused() const { return playing && paused; }
    bool isPlaying() const { return playing; }
    bool isPlayingVideo() const { return playing && mode == MODE_VIDEO; }
    const char *currentPath() const { return curPath; }
    void setOnDone(DoneCb cb) { onDone = cb; }
    void setLoop(bool l) { loop = l; }
    const char *lastError() const { return errMsg; }   // "" = không lỗi; khác rỗng = lần phát gần nhất thất bại (lý do)
    int progressPct() const { return pct; }    // 0..100 (âm thanh: theo byte đã đọc)

    // --- Móc nối với màn hình LVGL (video) ---
    static bool blocksFlush();     // true: LVGL KHÔNG được ghi lên TFT
    static void uiPoll();          // gọi trong UI task: vừa hết video thì invalidate toàn màn hình

    // --- Visualizer: phổ 16 dải log 60 Hz..9 kHz, 0..255 (0 khi không phát / tạm dừng). Gọi từ UI task ---
    static const int BANDS = 16;
    void getBands(uint8_t *out) const;

    // Thống kê video lần phát gần nhất
    uint32_t framesShown() const { return nShown; }
    uint32_t framesDropped() const { return nDropped; }

private:
    enum Mode { MODE_AUDIO, MODE_VIDEO };

    MxPlayer() = default;
    bool start(Mode m, const char *path, bool blocking);
    static void taskEntry(void *arg);
    void run();
    bool playWav(fs::File &f);
    bool playMp3(fs::File &f);
    bool playAvi(fs::File &f);
    uint64_t holdWhilePaused();

    volatile bool playing = false;
    volatile bool stopReq = false;
    volatile bool loop = false;
    volatile bool paused = false;
    volatile int pct = 0;
    volatile uint32_t nShown = 0, nDropped = 0;
    Mode mode = MODE_AUDIO;
    char curPath[96] = {0};
    char errMsg[48] = {0};
    void setErr(const char *m) { strlcpy(errMsg, m, sizeof(errMsg)); Serial.printf("[MxPlayer] LỖI: %s\n", m); }
    TaskHandle_t task = NULL;
    DoneCb onDone = nullptr;
};